#pragma once
#include "history.hpp"
#include "compat/runtime/award_ranking.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::month_ratings {
struct Candidate {
    Cpu& c;
    Word row;
    int appearances() const { return c.i8(row + 10); }
    int age() const { return c.i8(row + 11); }
    int total() const { return c.i16(row + 8); }
    Word division() const { return c.u32(row + 4); }
};

// The sort groups every player with fewer than three appearances together.
// Lowering the threshold later does not rerank that group by its grades.
inline void comparePlayers(State& s, Port* port) {
    Call f(s, 0x104442b0, port);
    auto& c = f.c;
    const Candidate first{c, c.r(3)}, second{c, c.r(4)};
    compat::award_ranking::byAverage(c, first, second, -0x4a34, 0);
    c.finish();
}

struct Selection : Call {
    using Call::Call;
    const Word division = c.r(4);
    const int limit = std::int8_t(c.r(5));
    Word staff{};
    Word older = 0;

    bool qualifies(Candidate player, int minimum) {
        if (division != Word(-1) && player.division() != division) return false;
        const auto games = player.appearances();
        c.set(4, Word(games));
        if (games < minimum) return false;
        c.set(4, Word(limit));
        if (limit != -1) {
            // Older players count on every pass, even when the same
            // player has already been counted at a higher threshold.
            if (player.age() > limit) {
                ++older;
                return false;
            }
            if (Int(older) < 3) return false;
        }
        const auto id = c.u32(player.row);
        const auto person = c.u32(staff) + id * 0x70;
        c.set(4, person);
        c.compare(0, Int(division), -1);
        if (division == Word(-1)) return true;
        const Word club = c.u32(person + 0x24);
        c.set(4, club);
        if (!club) return false;
        const Word current = c.u32(club + 0x30);
        c.set(4, current);
        if (!current) return false;
        const Word key = c.u32(current);
        c.compare(0, Int(key), Int(division));
        return key == division;
    }

    void run() {
        save<26>();
        staff = c.toc(-0x7be0);
        c.set({{28, c.r(5)}, {26, history.base}, {27, division}, {31, staff}, {6, c.toc(-0x61d0)},
               {30, 0}, {29, 3}, {5, History::stride}});
        push(0x50);
        c.set(3, history.rows());
        c.set(4, history.count());
        owned<try_modern_qsort4x>(0x10768300, 0x104441bc);
        for (int minimum = 3; minimum >= 0; --minimum) {
            auto row = history.rows();
            Word index = 0;
            while (Int(index) < Int(history.count())) {
                if (qualifies({c, row}, minimum)) {
                    c.set(5, index);
                    return finish<26>(0x50, row);
                }
                ++index;
                row += History::stride;
            }
            c.set(5, index);
        }
        record(Word(-1));
        finish<26>(0x50, 0);
    }
};

inline void select(State& s, Port* port) { Selection(s, 0x10444180, port).run(); }
} // namespace cm::aot::month_ratings

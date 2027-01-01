#pragma once
#include "history.hpp"
#include "guest_fpu.hpp"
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
    const auto left = first.appearances();
    c.set({{0, std::uint8_t(left)}, {6, Word(left)}});
    c.compare(0, left, 3);
    const auto right = second.appearances();
    if (left < 3) {
        c.set({{0, Word(right - 3)}, {3, right >= 3}, {4, Word(right >> 31)}, {5, Word(right)}});
        s.wr<1>(guest::reg::xer_ca, right < 0);
        return c.finish();
    }
    c.set({{0, Word(right)}, {7, Word(right)}});
    c.compare(0, right, 3);
    if (right < 3) {
        c.set({{0, 0x80000000u + Word(left)}, {3, Word(-1)}});
        s.wr<1>(guest::reg::xer_ca, 0);
        return c.finish();
    }

    // Materialize both signed sums and game counts through the caller's
    // four double slots. Keep the original single-precision divisions.
    const auto firstTotal = first.total();
    c.set({{0, Word(firstTotal)}, {5, 0x43300000}});
    const auto secondTotal = second.total();
    constexpr auto biased = [](Int x) { return Word(x) ^ 0x80000000; };
    c.set({{4, biased(left)}, {6, biased(firstTotal)}, {0, biased(right)}, {3, biased(secondTotal)}});
    c.set(7, c.toc(-0x4a34));
    const auto sp = c.sp();
    c.put32(sp - 4, c.r(6));
    c.set_f(3, c.f64(c.r(7)));
    c.put32(sp - 8, 0x43300000);
    c.set_f(0, c.f64(sp - 8));
    c.put32(sp - 12, c.r(4));
    guest::Fpu fp(c);
    c.set_f(2, fp.fsubs(c.f(0), c.f(3)));
    c.put32(sp - 16, 0x43300000);
    c.set_f(0, c.f64(sp - 16));
    c.put32(sp - 20, c.r(3));
    c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
    c.put32(sp - 24, 0x43300000);
    c.set_f(1, c.f64(sp - 24));
    c.set_f(2, fp.fdivs(c.f(2), c.f(0)));
    c.put32(sp - 28, c.r(0));
    c.put32(sp - 32, 0x43300000);
    c.set_f(0, c.f64(sp - 32));
    c.set_f(1, fp.fsubs(c.f(1), c.f(3)));
    c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
    c.set_f(0, fp.fdivs(c.f(1), c.f(0)));
    fp.fcmp(0, c.f(2), c.f(0));
    if (c.cr(0) & 4) c.set(3, Word(-1));
    else {
        Word conditions = 0;
        for (unsigned i = 0; i < 8; ++i) conditions = (conditions << 4) | (c.cr(i) & 15);
        c.set({{0, conditions}, {3, conditions >> 31}});
    }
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

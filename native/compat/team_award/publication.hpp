#pragma once
#include "team.hpp"
#include "staff_records_adapter.hpp"
#include "award_base_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "news_adapter.hpp"
#include "record_list_adapter.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::team_award {
struct Registration : Method {
    using Method::Method;

    // Only the eleven starters receive personal records. A club index
    // of zero is retained in the team but treated as absent here.
    void credit(Word index) {
        c.set(4, team.base + Team::stride * index);
        c.set(3, c.u32(team.player(index)));
        c.compare(0, Int(c.r(3)), 0);
        if (Int(c.r(3)) < 0) return;
        c.set(0, c.u32(team.player(index) + 16));
        c.set(3, c.r(3) * 112);
        c.set(4, c.u32(c.r(30)));
        c.set(25, c.r(4) + c.r(3));
        if (Int(c.r(0)) > 0) {
            c.set(0, c.r(0) * 584);
            c.set(3, c.u32(c.r(28)));
            c.set(24, c.r(3) + c.r(0));
        } else c.set(24, 0);
        c.compare_logical(0, c.r(25), 0);
        if (c.r(25)) {
            c.set(5, Word(c.i16(team.base + 24)));
            c.set(3, c.r(25));
            c.set(6, Word(c.i16(team.base + 26)));
            c.set(4, c.r(24));
            c.set(7, c.u8(team.base + 28));
            owned<try_modern_award_base>(0x10435c50, 0x1044b558);
        }
        c.set({{3, c.u32(c.r(27))}, {4, c.r(25)}, {6, c.u32(team.base + 8)}, {5, c.r(24)},
               {7, c.u16(team.base + Team::from + 2)}, {8, c.u8(team.base + Team::period)}});
        owned<try_modern_staff_records>(0x103853d0, 0x1044b574);
    }

    void run() {
        save<23>();
        c.set({{31, team.base}, {7, c.toc(-0x7bb4)}, {27, c.toc(-0x7b48)}, {4, team.player(0)},
               {28, c.toc(-0x7be8)}, {5, team.base + Team::head}, {29, c.toc(-0x4a00)},
               {6, team.base + Team::tail}, {30, c.toc(-0x7be0)}});
        push(0x60);
        c.set(3, c.u32(c.r(7)));
        owned<try_modern_award_manager>(0x10437160, 0x1044b4ec);
        for (Word i = 0; i < 11; ++i) {
            c.set({{23, i}, {26, i * Team::stride}});
            credit(i);
        }
        c.set({{23, 11}, {26, 11 * Team::stride}, {0, 11}, {3, team.base}});
        c.compare(0, 11, 11);
        owned<try_modern_team_award>(0x1044b6f0, 0x1044b590);
        c.set(3, 0);
        c.set_f(0, c.f32(c.r(29)));
        c.set(4, 0);
        clearPlayers(*this, 5, 4, 3);
        finish<23>(0x60, c.r(3));
    }

    // The live team is added to the returned list only if complete.
    // The original attempts the append even if list allocation failed.
    void history() {
        save<32>();
        spill(31);
        c.set(5, c.toc(-0x7bb4));
        spill(30);
        c.set(30, team.base);
        push(0x40);
        c.set(4, c.u32(team.base + Team::head));
        c.set(3, c.u32(c.r(5)));
        c.set(5, c.u32(team.base + Team::tail));
        owned<try_modern_award_manager>(0x104371a0, 0x1044b67c);
        c.set(0, c.u8(team.base + Team::bench));
        c.set(31, c.r(3));
        c.set(4, Word(c.i8(team.base + Team::count)));
        c.set(3, Word(std::int8_t(c.r(0))));
        c.set(0, c.r(3) + 11);
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        if (Int(c.r(4)) >= Int(c.r(0))) {
            c.compare_logical(0, c.r(31), 0);
            if (!c.r(31)) {
                c.set(3, 16);
                auto& s = c.s;
                service<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                    0x1044b6ac, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                    s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
                c.set(31, c.r(3));
                record(c.r(31));
                if (c.r(31)) owned<try_modern_utility_object>(0x10738c00, 0x1044b6b8);
            }
            c.set({{3, c.r(31)}, {4, team.player(0)}, {5, 580}});
            owned<try_modern_record_list>(0x10738d10, 0x1044b6c8);
        }
        restore<30>(0x40, c.r(31));
    }
};

inline void registerTeam(State& s, Port* port) { Registration(s, 0x1044b4b0, port).run(); }
inline void readHistory(State& s, Port* port) { Registration(s, 0x1044b650, port).history(); }

// One story per human club, including reserves. For up to three players
// it contains their names. Larger groups get only the club and count.
// Marking each club as consumed also modifies the in-memory team.
struct Stories : Method {
    using Method::Method;
    Word item() const { return c.sp() + 0x3c; }
    Word indices() const { return c.sp() + 0x38; }

    bool inRange(Word index) {
        c.set(0, c.u8(team.base + Team::bench));
        c.set(4, Word(std::int8_t(index)));
        c.set(3, Word(std::int8_t(c.r(0))));
        c.set(0, c.r(3) + 11);
        c.compare(0, Int(c.r(4)), Int(c.r(0)));
        return Int(c.r(4)) < Int(c.r(0));
    }

    void collect(Word index) {
        c.set(0, Word(std::int8_t(index)));
        c.set(26, c.u32(team.base + c.r(24)));
        c.set({{7, c.r(0) * Team::stride}, {8, index}, {6, indices()}, {5, Word(-1)}});
        while (inRange(c.r(8))) {
            c.set(3, c.r(7) + Team::players + 16);
            const auto club = team.base + c.r(3);
            c.set(0, c.u32(club));
            if (c.r(0) == c.r(26)) {
                const int n = std::int8_t(c.r(27));
                if (n < 3) c.put8(indices() + n, c.r(8));
                c.set(27, c.r(27) + 1);
                c.put32(club, Word(-1));
            }
            c.set({{7, c.r(7) + Team::stride}, {8, c.r(8) + 1}});
        }
    }

    void field(Word index, Word value) {
        c.set({{3, item()}, {4, index}, {5, value}});
        owned<try_modern_news>(0x102cb4b0, 0x1044b7e0 + 16 * index);
    }

    void names() {
        c.set(24, Word(std::int8_t(c.r(27))));
        c.compare(0, Int(c.r(24)), 3);
        if (Int(c.r(24)) > 3) return;
        c.set({{27, indices()}, {23, 6}, {22, 0}});
        for (;;) {
            c.set(0, Word(std::int8_t(c.r(22))));
            c.compare(0, Int(c.r(0)), Int(c.r(24)));
            if (Int(c.r(0)) >= Int(c.r(24))) break;
            c.set(4, c.r(23));
            c.set(0, Word(c.i8(indices() + c.r(0))));
            c.set(21, team.player(c.r(0)));
            for (Word offset : {0, 4, 8, 12}) {
                c.set({{5, c.u32(c.r(21) + offset)}, {4, c.r(23)}, {3, item()}, {23, c.r(23) + 1}});
                owned<try_modern_news>(0x102cb4b0, 0x1044b878 + 5 * offset);
            }
            c.set(22, c.r(22) + 1);
        }
    }

    void notify(Word index) {
        c.set({{24, c.r(29) + Team::players + 16}, {27, 0}});
        c.set(0, c.u32(team.base + c.r(24)));
        c.compare(0, Int(c.r(0)), -1);
        if (Int(c.r(0)) < 0) return;
        c.set(0, c.r(0) * 584);
        c.set({{3, c.u32(c.r(31)) + c.r(0)}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
        owned<try_modern_human_manager>(0x1014c2e0, 0x1044b75c);
        c.set(0, Word(std::int8_t(c.r(3))));
        record(c.r(0));
        if (!c.r(0)) return;
        collect(index);
        field(0, c.u32(team.base + 16));
        field(1, c.u32(team.base + 20));
        field(2, c.u16(team.base + Team::from + 2));
        field(3, c.u16(team.base + Team::to + 2));
        field(4, Word(std::int8_t(c.r(27))));
        field(5, c.r(26));
        names();
        c.set(0, c.r(26) * 584);
        c.set(5, c.u32(c.r(31)));
        c.set({{3, c.u32(c.r(30))}, {4, item()}, {5, c.r(5) + c.r(0)}});
        owned<try_modern_news>(0x102cc140, 0x1044b8dc);
    }

    void run() {
        save<21>();
        c.set({{30, c.toc(-0x7bf0)}, {25, team.base}, {31, c.toc(-0x7be8)}, {4, 27}, {5, 0}});
        push(0x150);
        c.set(3, item());
        owned<try_modern_news>(0x102bdf90, 0x1044b71c);
        c.set({{28, 0}, {29, 0}});
        while (inRange(c.r(28))) {
            notify(c.r(28));
            c.set({{29, c.r(29) + Team::stride}, {28, c.r(28) + 1}});
        }
        finish<21>(0x150, c.r(3));
    }
};

inline void publish(State& s, Port* port) { Stories(s, 0x1044b6f0, port).run(); }
} // namespace cm::aot::team_award

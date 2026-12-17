#pragma once
#include "engine/squad_manager/team.hpp"
#include "numbering.hpp"
#include "match_man_adapter.hpp"

namespace cm::aot::squad_manager {
struct Lineup : Numbering {
    static constexpr Word candidates = 0x80, flags = 0x58, numbered_slots = 0x148, selected = 0x210;
    static constexpr int places = int(rules::positions.size());
    static_assert(places == 20 && flags + 2 * places == candidates);

    // Copy at most fifty permanent staff members across both lists.
    // The second club's count is read after resolving its address.
    template <bool Second> void collect() {
        constexpr unsigned count = Second ? 5 : 4, offset = Second ? 6 : 5, person = Second ? 7 : 6,
                           index = Second ? 8 : 7, source = Second ? 3 : 29, output = Second ? 4 : 3;
        if constexpr (Second) c.set(index, 0);
        c.set(count, c.u32(c.r(22)));
        c.set(output, c.sp() + candidates);
        if constexpr (!Second) c.set(index, 0);
        c.set(offset, 0);
        while (below(index, rules::maximum_number) && (!Second || below(23, rules::maximum_number))) {
            c.s.step(Second ? 0x104ad1fc : 0x104ad188);
            c.set(0, c.r(offset) + 0x98);
            c.set(person, c.u32(c.r(source) + c.r(0)));
            c.compare_logical(0, c.r(person), 0);
            if (c.r(person)) {
                c.set(0, c.u32(c.r(person)));
                c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(count)));
                if (std::int32_t(c.r(0)) < std::int32_t(c.r(count))) {
                    c.set(0, Word(std::int8_t(c.r(23))));
                    c.set(23, c.r(23) + 1);
                    c.set(0, 4 * c.r(0));
                    c.put32(c.r(output) + c.r(0), c.r(person));
                }
            }
            c.set({{offset, c.r(offset) + 4}, {index, c.r(index) + 1}});
        }
    }
    void collect_players() {
        c.set(3, c.sp() + numbered_slots);
        clear(0x104ad160);
        c.set({{3, c.sp() + selected}, {4, 0}, {5, 4 * rules::maximum_number}});
        clear(0x104ad170);
        collect<false>();
        c.set({{3, c.r(29)}, {4, 0}, {5, 1}});
        call.owned<try_modern_database>(0x100ce320, 0x104ad1dc);
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) collect<true>();
    }
    // The mask table doubles as visible scratch. Keep each halfword,
    // including live offsets and reused values on a partial stack.
    void formation() {
        constexpr auto& m = rules::positions;
        // These masks are also live offsets or reused register values.
        // A change to any repeated role must update its ABI source.
        static_assert(m[0] == 1 && m[11] == 16 && m[13] == 4);
        static_assert(m[5] == m[4] && m[7] == m[3] && m[9] == m[8] && m[12] == m[0] && m[15] == m[14] &&
                      m[16] == m[11] && m[17] == m[13] && m[18] == m[14] && m[19] == m[13]);
        c.set({{12, 0}, {4, 3}, {5, c.sp() + flags}, {0, m[0]}, {6, 0}, {8, 9}});
        c.put16(c.r(5) + c.r(6), c.r(0));
        c.set({{6, 2 * c.r(0)}, {7, m[1]}, {3, 2}});
        c.put16(c.r(5) + c.r(6), c.r(7));
        c.set({{6, 2 * c.r(3)}, {7, m[2]}, {4, 2 * c.r(4)}});
        c.put16(c.r(5) + c.r(6), c.r(7));
        c.set({{10, m[3]}, {11, m[13]}, {6, 6}});
        c.put16(c.r(5) + c.r(4), c.r(10));
        c.set({{7, 2 * c.r(11)}, {9, m[4]}, {3, 5}});
        c.put16(c.r(5) + c.r(7), c.r(9));
        c.set({{7, 2 * c.r(3)}, {6, 2 * c.r(6)}, {4, 7}});
        c.put16(c.r(5) + c.r(7), c.r(9));
        c.set({{9, m[6]}, {7, 10}, {3, 8}});
        c.put16(c.r(5) + c.r(6), c.r(9));
        c.set({{9, 2 * c.r(4)}, {22, m[8]}, {8, 2 * c.r(8)}});
        c.put16(c.r(5) + c.r(9), c.r(10));
        c.set({{9, 2 * c.r(3)}, {3, 12}, {7, 2 * c.r(7)}});
        c.put16(c.r(5) + c.r(9), c.r(22));
        c.set({{25, 2 * c.r(3)}, {4, 11}, {6, m[11]}});
        c.put16(c.r(5) + c.r(8), c.r(22));
        c.set({{22, m[10]}, {8, 15}, {10, 13}});
        c.put16(c.r(5) + c.r(7), c.r(22));
        c.set({{22, 2 * c.r(4)}, {4, 18}, {9, 14}});
        c.put16(c.r(5) + c.r(22), c.r(6));
        c.set({{22, 2 * c.r(10)}, {10, 2 * c.r(9)}, {26, 2 * c.r(4)}});
        c.put16(c.r(5) + c.r(25), c.r(0));
        c.set({{3, 19}, {25, 38}, {0, m[14]}});
        c.put16(c.r(5) + c.r(22), c.r(11));
        c.set({{7, 17}, {22, 34}, {8, 2 * c.r(8)}});
        c.put16(c.r(5) + c.r(10), c.r(0));
        c.set({{9, 2 * c.r(6)}, {4, c.r(23)}, {10, c.r(29)}});
        c.put16(c.r(5) + c.r(8), c.r(0));
        c.set({{3, c.sp() + candidates}, {8, c.sp() + selected}, {7, rules::secondary_places}});
        c.put16(c.r(5) + c.r(9), c.r(6));
        c.set({{6, rules::starters}, {9, rules::selection_mask}});
        c.put16(c.r(5) + c.r(22), c.r(11));
        c.put16(c.r(5) + c.r(26), c.r(0));
        c.put16(c.r(5) + c.r(25), c.r(11));
    }
    void select_lineup() {
        formation();
        for (Word i = 0; i < 7; ++i) c.put32(c.sp() + 0x38 + i * 4, c.r(12));
        call.owned<try_modern_match_man>(0x10210c50, 0x104ad39c);
    }
    bool picked() {
        c.set({{4, c.sp() + selected}, {12, 0}, {11, 0}, {7, 0}});
        for (;;) {
            c.set(5, Word(std::int8_t(c.r(11))));
            c.compare(0, std::int32_t(c.r(5)), places);
            if (std::int32_t(c.r(5)) >= places) break;
            c.s.step(0x104ad3c8);
            c.set(6, c.u32(c.r(4)));
            c.set(5, c.u32(c.r(3)));
            c.compare_logical(0, c.r(6), c.r(5));
            if (c.r(6) == c.r(5)) {
                c.set(12, 1);
                break;
            }
            c.set({{7, c.r(7) + 4}, {4, c.r(4) + 4}, {11, c.r(11) + 1}});
        }
        c.set(4, Word(std::int8_t(c.r(12))));
        call.record(c.r(4));
        return c.r(4) != 0;
    }
    void append() {
        c.set(6, c.sp() + selected);
        c.set({{7, c.r(9)}, {4, c.r(6) + c.r(9)}});
        for (;;) {
            c.set(5, Word(std::int8_t(c.r(24))));
            c.compare(0, std::int32_t(c.r(5)), rules::maximum_number);
            if (std::int32_t(c.r(5)) >= rules::maximum_number) return;
            c.s.step(0x104ad410);
            c.set(5, c.u32(c.r(4)));
            c.compare_logical(0, c.r(5), 0);
            if (!c.r(5)) {
                c.set(4, c.sp() + candidates);
                c.set(4, c.u32(c.r(4) + c.r(8)));
                c.put32(c.r(6) + c.r(9), c.r(4));
                return;
            }
            c.set({{7, c.r(7) + 4}, {4, c.r(4) + 4}, {9, c.r(9) + 4}, {24, c.r(24) + 1}});
        }
    }
    // Each lookup searches only the twenty lineup places. Newly
    // appended reserves do not become part of the lookup interval.
    void include_remaining() {
        c.set({{10, 0}, {0, Word(std::int8_t(c.r(23)))}, {8, 0}, {3, c.sp() + candidates}, {9, 0}});
        for (;;) {
            c.set(4, Word(std::int8_t(c.r(10))));
            c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
            if (std::int32_t(c.r(4)) >= std::int32_t(c.r(0))) return;
            c.s.step(0x104ad3b4);
            if (!picked()) append();
            c.set({{8, c.r(8) + 4}, {3, c.r(3) + 4}, {10, c.r(10) + 1}});
        }
    }
    void order_reserves() { order(selected + 4 * places, rules::maximum_number - places, 0x104ad478); }
    void close_gaps() {
        c.set({{8, 0}, {3, c.sp() + selected}, {9, 0}});
        while (below(9, rules::maximum_number)) {
            c.s.step(0x104ad488);
            c.set(7, c.u32(c.r(3)));
            c.compare_logical(0, c.r(7), 0);
            if (c.r(7)) move_forward();
            c.set({{3, c.r(3) + 4}, {9, c.r(9) + 1}});
        }
    }
    void move_forward() {
        c.set({{5, Word(std::int8_t(c.r(9)))}, {0, Word(std::int8_t(c.r(8)))}});
        c.compare(0, std::int32_t(c.r(5)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(5)) <= std::int32_t(c.r(0))) return;
        c.set(6, 4 * c.r(0));
        c.set(0, c.sp() + selected);
        c.set(4, c.r(0) + c.r(6));
        while (below(8, std::int32_t(c.r(5)))) {
            c.s.step(0x104ad4cc);
            c.set(0, c.u32(c.r(4)));
            c.compare_logical(0, c.r(0), 0);
            if (!c.r(0)) break;
            c.set({{6, c.r(6) + 4}, {4, c.r(4) + 4}, {8, c.r(8) + 1}});
        }
        c.set({{4, Word(std::int8_t(c.r(8)))}, {0, Word(std::int8_t(c.r(9)))}});
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(4)) >= std::int32_t(c.r(0))) return;
        c.set(0, 4 * c.r(4));
        c.set(4, c.sp() + selected);
        c.put32(c.r(4) + c.r(0), c.r(7));
        c.set({{0, 0}, {8, c.r(8) + 1}});
        c.put32(c.r(3), c.r(0));
    }
};
} // namespace cm::aot::squad_manager

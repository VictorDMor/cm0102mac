#pragma once
#include "numbering.hpp"
#include "match_man_adapter.hpp"
#include "engine/squad_manager/selection.hpp"

namespace cm::aot::squad_manager {
struct Candidates : Numbering {
    static constexpr Word squad = 0x8c, eligible = 0x154, masks = 0x58, selected = 0x21c;
    bool opening() {
        c.set(0, Word(std::int8_t(c.r(20))));
        c.compare(0, std::int32_t(c.r(0)), 1);
        return rules::new_registration(std::int8_t(c.r(0)));
    }
    void collect() {
        c.set(4, c.sp() + squad);
        call.owned<try_modern_database>(0x100d06f0, 0x104ae1a4);
        if (opening()) call.byte(21);
        c.set({{26, rules::selection_mask},
               {27, Word(rules::extra_places(std::int8_t(c.r(20)), std::int8_t(c.r(21)) != 0))}});
        c.set({{3, c.sp() + selected}, {4, 0}, {5, 4 * rules::maximum_number}});
        clear(0x104ae1e4);
    }
    bool permanent() {
        c.set(25, c.u32(c.r(18)));
        c.compare_logical(0, c.r(25), 0);
        if (!c.r(25)) return false;
        c.set(3, c.u32(c.r(25)));
        c.set(0, c.u32(c.r(31)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) < std::int32_t(c.r(0));
    }
    bool restricted() {
        c.set(3, c.u32(c.r(30)));
        c.set(4, c.r(25));
        call.owned<try_modern_contract_manager>(0x10082f20, 0x104ae21c);
        c.compare_logical(0, c.r(3), 0);
        c.put32(c.r(29), c.r(3));
        if (!(c.cr(0) & 2)) {
            const auto flags = c.u8(c.r(3) + Contract::status);
            const auto kind = Word(std::int8_t(flags) >> 2);
            c.s.wr<1>(guest::reg::xer_ca, kind <= 5);
            c.set(0, rules::restricted_contract(flags));
        } else
            c.set(0, 0);
        c.compare(0, std::int32_t(c.r(0)), 0);
        return c.r(0) != 0;
    }
    bool has_second_contract() {
        c.set(3, c.u32(c.r(30)));
        c.set(4, c.r(25));
        call.owned<try_modern_contract_manager>(0x10083110, 0x104ae260);
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) return true;
        c.set(3, Word(c.i8(c.r(25) + Person::registration)));
        return false;
    }
    bool blocked(Word bit) {
        c.set(0, c.r(3) & bit);
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    void include() {
        c.set({{0, 4u * Word(std::int8_t(c.r(22)))}, {3, c.sp() + eligible}, {22, c.r(22) + 1}});
        c.put32(c.r(3) + c.r(0), c.r(25));
    }
    bool has_status() {
        c.set(3, c.u8(c.r(25) + Person::registration));
        return call.byte(3);
    }
    void update_previous() {
        const auto previous = std::int8_t(c.r(3));
        c.set(0, Word(previous));
        c.compare(0, previous, rules::provisional);
        if (previous != rules::provisional) c.compare(0, previous, rules::removed);
        const int revised = rules::carry_forward(previous);
        if (revised != previous) {
            c.set(0, Word(revised));
            c.put8(c.r(25) + Person::registration, c.r(0));
        }
        c.set(0, c.u8(c.r(25) + Person::registration));
        c.compare(0, std::int32_t(c.r(0)), rules::confirmed);
        if (c.r(0) == rules::confirmed) c.set(24, c.r(24) + 1);
    }
    void filter() {
        c.set({{18, c.sp() + squad}, {28, 0}});
        while (below(28, rules::maximum_number)) {
            c.s.step(0x104ae1f0);
            rules::consider_candidate(*this);
            c.set({{18, c.r(18) + 4}, {28, c.r(28) + 1}});
        }
    }
    void pick() {
        constexpr auto& m = rules::registration_positions;
        struct Source {
            unsigned reg, position;
        };
        static constexpr Source sources[]{{11, 14}, {12, 13}, {17, 0}, {18, 11}, {31, 3}, {30, 4},
                                          {28, 8},  {3, 1},   {5, 2},  {29, 6},  {25, 10}};
        for (auto [reg, position] : sources) c.set(reg, m[position]);
        c.put16(c.sp() + masks, c.r(17));
        c.set({{0, 0}, {4, c.r(22)}});
        c.put16(c.sp() + masks + 2, c.r(3));
        c.set({{7, c.r(27)}, {10, c.r(19)}, {3, c.sp() + eligible}});
        c.put16(c.sp() + masks + 4, c.r(5));
        c.set({{5, c.sp() + masks}, {8, c.sp() + selected}, {9, Word(std::int16_t(c.r(26)))}});
        c.put16(c.sp() + masks + 6, c.r(31));
        c.set(6, rules::starters);
        // The remaining masks come from registers loaded before the first
        // write. Derive the mapping from the portable formation.
        constexpr auto fields = [] consteval {
            constexpr auto& masks = rules::registration_positions;
            std::array<unsigned, masks.size() - 4> result{};
            for (unsigned i = 0; i < result.size(); ++i) {
                for (auto [reg, position] : sources)
                    if (masks[i + 4] == masks[position]) result[i] = reg;
                if (!result[i] || result[i] == 3 || result[i] == 5) throw "Missing live mask register";
            }
            return result;
        }();
        for (Word i = 0; i < std::size(fields); ++i) c.put16(c.sp() + masks + 8 + i * 2, c.r(fields[i]));
        for (Word i = 0; i < 7; ++i) c.put32(c.sp() + 0x38 + 4 * i, c.r(0));
        call.owned<try_modern_match_man>(0x10210c50, 0x104ae3cc);
    }
};
} // namespace cm::aot::squad_manager

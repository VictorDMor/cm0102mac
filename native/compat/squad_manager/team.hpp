#pragma once
#include "lineup.hpp"

namespace cm::aot::squad_manager {
struct Team : Lineup {
    using Decision = rules::Decision;
    Word entry() const { return c.r(25) + c.r(26); }
    bool present() {
        c.set(4, c.u32(entry()));
        c.compare_logical(0, c.r(4), 0);
        return c.r(4) != 0;
    }
    bool needs_contract() {
        c.set(0, Word(std::int8_t(c.r(24))));
        c.compare(0, std::int32_t(c.r(0)), rules::last_unrestricted);
        return std::int32_t(c.r(0)) > rules::last_unrestricted;
    }
    bool eligible(Word back = 0x104ad548) {
        c.set(3, c.u32(c.r(27)));
        c.set(5, c.r(29));
        call.owned<try_modern_contract_manager>(0x10082f90, back);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, c.u8(c.r(3) + 0x60));
        c.set(0, c.r(0) & 15);
        c.compare(0, std::int32_t(c.r(0)), 6);
        if (c.r(0) != 6) c.compare(0, std::int32_t(c.r(0)), 7);
        return rules::eligible_role(c.r(0));
    }
    void update(Word number, Word back) {
        c.set(4, c.u32(entry()));
        c.set({{3, c.r(28)}, {5, c.r(29)}, {6, number}});
        call.manager(0x104ade40, back);
    }
    void clear_ineligible() { update(0, 0x104ad580); }
    void read(Word at, Word back) {
        c.set(4, c.u32(at));
        c.set({{3, c.r(28)}, {5, c.r(29)}});
        call.manager(0x104add10, back);
    }
    bool numbered() {
        read(entry(), 0x104ad594);
        return magnitude(0x104ad59c, 23);
    }
    void take_place_if_free() {
        c.set(5, c.sp() + numbered_slots);
        c.set(0, c.u32(c.r(5) + c.r(26)));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return;
        c.set(4, c.u32(entry()));
        c.set(22, Word(std::int8_t(c.r(24))));
        c.set(0, Word(rules::signed_number(c.r(22), false)));
        c.s.wr<1>(guest::reg::xer_ca, 1);
        c.set(3, c.r(28));
        c.put32(c.r(5) + c.r(26), c.r(4));
        c.set({{5, c.r(29)}, {6, Word(std::int8_t(c.r(0)))}});
        call.manager(0x104ade40, 0x104ad6bc);
        c.set({{3, Word(std::int8_t(c.r(31)))}, {0, c.r(22) + 1}});
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(3)));
        if (std::int32_t(c.r(0)) > std::int32_t(c.r(3))) c.set(3, c.r(0));
        c.set(31, Word(std::int8_t(c.r(3))));
    }
    Decision decide() {
        c.set({{4, 4 * c.r(23)}, {3, c.sp() + numbered_slots}});
        c.set(0, c.r(4) - 4);
        c.set(0, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(0), 0);
        return rules::existing(std::int8_t(c.r(24)), std::int32_t(c.r(23)), c.r(0) != 0, std::int8_t(c.r(30)) != 0);
    }
    void apply(Decision decision) {
        if (decision == Decision::keep) return;
        if (decision != Decision::duplicate) call.byte(30);
        if (decision == Decision::make_negative) {
            c.set(0, 0u - c.r(23));
            update(Word(std::int8_t(c.r(0))), 0x104ad650);
            return;
        }
        Word back = 0x104ad5d0;
        if (decision != Decision::duplicate) {
            const bool starter = decision == Decision::remove_starter_number;
            c.set(0, Word(std::int8_t(c.r(24))));
            c.compare(0, std::int32_t(c.r(0)), starter ? rules::starters - 1 : rules::starters);
            back = starter ? 0x104ad608 : 0x104ad630;
        }
        update(0, back);
        c.set(23, 0);
    }
    void retain_if_numbered() {
        call.byte(23);
        if (std::int32_t(c.r(0)) <= 0) return;
        c.set({{4, Word(std::int8_t(c.r(23)))}, {0, Word(std::int8_t(c.r(31)))}});
        c.set(3, 4 * c.r(4));
        c.set(5, c.u32(entry()));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        c.set({{4, c.sp() + numbered_slots}, {3, c.r(3) - 4}, {0, c.r(31)}});
        c.put32(c.r(4) + c.r(3), c.r(5));
        if (c.cr(0) & 4) c.set(0, c.r(23));
        c.set(31, c.r(0));
    }
    void for_each_place() {
        c.set({{24, 0}, {25, c.sp() + selected}, {26, 0}});
        while (below(24, rules::maximum_number)) {
            c.s.step(0x104ad524);
            rules::assign_in_order(*this);
            c.set({{26, c.r(26) + 4}, {24, c.r(24) + 1}});
        }
    }
    void fill_missing() {
        c.set({{23, c.sp() + selected}, {22, 0}});
        while (below(22, rules::maximum_number)) {
            c.s.step(0x104ad6f8);
            c.set(4, c.u32(c.r(23)));
            c.compare_logical(0, c.r(4), 0);
            if (c.r(4) && below(22, rules::individual_limit) && eligible(0x104ad71c)) {
                read(c.r(23), 0x104ad750);
                if (!call.byte(3)) {
                    c.set(5, c.u32(c.r(23)));
                    c.set({{3, c.r(28)}, {4, c.r(29)}});
                    call.manager(0x104ad840, 0x104ad768);
                }
            }
            c.set({{23, c.r(23) + 4}, {22, c.r(22) + 1}});
        }
    }
    void publish() {
        const bool human = managed(c.r(29), 0x104ad794);
        c.set({{23, c.sp() + numbered_slots}, {22, 0}});
        while (below(22, rules::maximum_number)) {
            c.s.step(human ? 0x104ad7a8 : 0x104ad7ec);
            c.set(4, c.u32(c.r(23)));
            c.compare_logical(0, c.r(4), 0);
            if (c.r(4)) offer(c.r(22), human, c.r(28), c.r(4), c.r(29), human ? 0x104ad7c8 : 0x104ad80c);
            c.set({{23, c.r(23) + 4}, {22, c.r(22) + 1}});
        }
    }
};
inline void assign_team(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ad120, services);
    auto& c = call.cpu;
    call.save<22>();
    c.set({{29, c.r(4)}, {30, c.r(5)}});
    c.set(27, c.toc(slot::contracts));
    c.set(28, c.r(3));
    c.set(22, c.toc(slot::people));
    c.set({{24, 0}, {31, Word(-1)}, {23, 0}, {4, 0}, {5, 4 * rules::maximum_number}});
    call.push(0x300);
    Team team{{{call, c}}};
    rules::assign_team(team);
    call.finish<22>(0x300, c.r(3));
}
} // namespace cm::aot::squad_manager

#pragma once
#include "candidates.hpp"

namespace cm::aot::squad_manager {
struct Enrollment : Candidates {
    bool revision() {
        c.set(0, Word(std::int8_t(c.r(20))));
        c.compare(0, std::int32_t(c.r(0)), 3);
        return c.r(0) == 3;
    }
    bool chosen() {
        c.set({{4, c.sp() + selected}, {10, 0}, {9, 0}, {6, 0}});
        while (below(9, rules::full_squad)) {
            c.s.step(0x104ae414);
            c.set(0, c.u32(c.r(4)));
            c.compare_logical(0, c.r(0), c.r(8));
            if (c.r(0) == c.r(8)) {
                c.set(10, 1);
                break;
            }
            c.set({{6, c.r(6) + 4}, {4, c.r(4) + 4}, {9, c.r(9) + 1}});
        }
        return call.byte(10);
    }
    void review_player() {
        c.set(8, c.u32(c.r(3)));
        c.compare_logical(0, c.r(8), 0);
        if (!c.r(8)) return;
        c.set(0, c.u8(c.r(8) + Person::registration));
        c.compare(0, std::int32_t(c.r(0)), rules::confirmed);
        if (c.r(0) != rules::confirmed || chosen()) return;
        c.set(0, rules::omitted_status(call.byte(21)));
        c.put8(c.r(8) + Person::registration, c.r(0));
        c.set({{0, Word(std::int8_t(c.r(24) - 1))}, {4, rules::minimum_retained}, {23, c.r(23) + 1}});
        c.compare(0, std::int32_t(c.r(0)), rules::minimum_retained);
        c.set(4, rules::after_omission(std::int8_t(c.r(0))));
        c.set(24, Word(std::int8_t(c.r(4))));
    }
    void review_omissions() {
        c.set({{5, Word(std::int8_t(c.r(22)))}, {3, c.sp() + eligible}, {7, 0}});
        while (below(7, std::int32_t(c.r(5))) && below(23, rules::replacements)) {
            c.s.step(0x104ae3e8);
            review_player();
            c.set({{3, c.r(3) + 4}, {7, c.r(7) + 1}});
        }
    }
    bool place_open() {
        if (opening()) return true;
        c.set(0, Word(c.i8(c.r(4) + Person::registration)));
        c.compare(0, std::int32_t(c.r(0)), rules::confirmed);
        if (c.r(0) == rules::confirmed) return false;
        c.set(0, c.r(0) & rules::unavailable);
        call.record(c.r(0));
        return !c.r(0) && below(24, std::int32_t(c.r(5)));
    }
    void mark_selections() {
        c.set({{4, Word(std::int8_t(c.r(27)))}, {3, c.sp() + selected}, {6, 0}});
        c.set(5, c.r(4) + rules::starters);
        while (below(6, std::int32_t(c.r(5)))) {
            c.s.step(0x104ae4bc);
            c.set(4, c.u32(c.r(3)));
            c.compare_logical(0, c.r(4), 0);
            if (c.r(4) && place_open()) {
                c.set(0, rules::selected_status(call.byte(21)));
                c.put8(c.r(4) + Person::registration, c.r(0));
                c.set(24, c.r(24) + 1);
            }
            c.set({{3, c.r(3) + 4}, {6, c.r(6) + 1}});
        }
    }
};
inline void select_players(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae160, services);
    auto& c = call.cpu;
    call.save<17>();
    c.set({{19, c.r(4)}, {20, c.r(5)}});
    c.set(29, c.toc(slot::current_contract));
    c.set(21, c.r(6));
    c.set(30, c.toc(slot::contracts));
    c.set(3, c.r(19));
    c.set(31, c.toc(slot::people));
    c.set({{24, 0}, {23, 0}, {22, 0}, {5, 0}});
    call.push(0x330);
    Enrollment batch{{{call, c}}};
    rules::select_players(batch);
    call.finish<17>(0x330, c.r(24));
}
} // namespace cm::aot::squad_manager

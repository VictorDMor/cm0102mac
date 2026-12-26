#pragma once
#include "call.hpp"

namespace cm::aot::officials_manager {
inline void clear_duties(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::clear_duties, dispatch);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    c.set({{6, 0}, {5, 0}});
    // A write can change the count or the row base. Both are live.
    for (Word i = 0;; c.set(6, ++i)) {
        c.set(0, c.u32(manager.count()));
        c.compare(0, Signed(i), Signed(c.r(0)));
        if (Signed(i) >= Signed(c.r(0))) break;
        c.set(4, c.u32(manager.duties()));
        c.put8(c.r(4) + i, 0);
    }
    c.finish();
}

inline void duty(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::duty, dispatch);
    auto& c = call.cpu;
    c.set(3, c.u32(Manager{c.r(3)}.duties()));
    c.set(0, c.u32(Official{c.r(4)}.id()));
    c.set(3, c.u8(c.r(3) + c.r(0)));
    c.finish();
}

inline void age(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::age, dispatch);
    auto& c = call.cpu;
    const Official official{c.r(3)};
    call.save<32>();
    call.spill(31);
    const bool known = call.present(official.at);
    c.set(5, c.toc(slot::today));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.save_link();
    c.set(31, c.toc(slot::source));
    call.allocate_frame(0x70);
    if (!known) {
        call.alert<31, 30>({2657, 0x40, 0x38, 0x102d5a90});
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, ~Word{}}});
        c.put8(c.r(4), 0);
    } else {
        const auto day = c.i16(c.r(5));
        c.set(4, day);
        const auto birthday = c.i16(official.birth());
        c.set(0, birthday - day);
        call.record(c.r(0));
        const auto year = c.u16(official.birth() + 2);
        c.set(3, year);
        const auto current = c.u16(c.r(5) + 2);
        c.set(3, rules::age_on({birthday, year}, {day, current}));
    }
    call.restore<30>(0x70);
}
} // namespace cm::aot::officials_manager

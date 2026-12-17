#pragma once
#include "call.hpp"

namespace cm::aot::ruling_body {
// Unoverridden slots of the base table. Empty methods return the
// receiver intact. Two distinct slots have the same false answer.
inline void default_slot_14(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x105b3360);
    guest::Cpu c(s);
    c.set(3, 0);
    c.finish();
}
inline void accept_extension(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x105b3370);
    guest::Cpu c(s);
    c.set(3, 1);
    c.finish();
}
inline void write_no_extension(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x105b3380);
    guest::Cpu(s).finish();
}
inline void ignore_cards(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x105bc2a0);
    guest::Cpu(s).finish();
}
inline void no_warning(State& s, SemanticDependencyDispatch*) {
    GuestNativeScope scope(s, 0x105bcee0);
    guest::Cpu c(s);
    c.set(3, 0);
    c.finish();
}
inline void missing_name(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bcf80, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::text));
    c.set(4, 0);
    call.spill(30);
    c.set(5, 0);
    c.set(30, c.toc(slot::message));
    c.set(3, c.r(31));
    call.push(0x70);
    call.alert(c.r(31), c.r(30), {0x4a6, 0x40, 0x38, 0x105bcfb4});
    call.stop_game();
    call.restore<30>(0x70);
}

// The warning belongs to the national rulebook. A player with no
// booking is never inserted merely to answer this question.
inline void next_card(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bcef0, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(7));
    call.spill(30);
    c.set(30, c.r(6));
    call.spill(29);
    c.set(29, c.r(5));
    c.set(5, 0);
    call.spill(28);
    c.set(28, book.address);
    call.push(0x50);
    call.book(0x105bc2b0, 0x105bcf24);
    const Booking row{c.r(3)};
    c.set(4, row.address);
    call.record(row.address);
    if (row.address) {
        c.set(12, c.u32(book.address));
        c.set({{3, book.address}, {5, c.r(29)}, {6, c.r(30)}});
        c.set(12, c.u32(c.r(12) + 0x1c));
        c.set(7, c.r(31));
        call.method(0x105bcf48);
    } else
        c.set(3, 0);
    call.restore<28>(0x50);
}
} // namespace cm::aot::ruling_body

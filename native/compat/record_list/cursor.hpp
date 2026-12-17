#pragma once
#include "layout.hpp"
#include "guest_abi.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::record_list {
// Both directions consume the record at the old cursor. A null payload
// still moves the cursor. At end-of-list r4 and r0 are untouched.
template <bool Forward> void take(State& s, SemanticDependencyDispatch*) {
    constexpr Word entry = Forward ? 0x10738e00 : 0x10738e30;
    guest::Cpu c(s);
    const List list{c.r(3)};
    s.step(entry);
    s.charge(2);
    c.set(5, c.u32(list.current()));
    const Node node{c.r(5)};
    c.compare_logical(0, node.address, 0);
    if (node) {
        s.step(entry + 12);
        s.charge(4);
        c.set(4, c.u32(node.payload()));
        c.set(0, c.u32(Forward ? node.successor() : node.predecessor()));
        c.put32(list.current(), c.r(0));
        c.set(3, c.r(4));
    } else {
        s.step(entry + 32);
        s.charge(1);
        c.set(3, 0);
    }
    c.finish();
}
inline constexpr auto next = take<true>;
inline constexpr auto previous = take<false>;

inline void peek(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    s.step(0x10738ff0);
    s.charge(2);
    c.set(3, c.u32(List{c.r(3)}.current()));
    c.compare_logical(0, c.r(3), 0);
    if (c.r(3)) {
        s.step(0x10738ffc);
        c.set(3, c.u32(Node{c.r(3)}.payload()));
        s.step(0x10739000);
    } else {
        s.step(0x10739004);
        s.charge(1);
        c.set(3, 0);
    }
    c.finish();
}
} // namespace cm::aot::record_list

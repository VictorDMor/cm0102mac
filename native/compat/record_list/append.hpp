#pragma once
#include "call.hpp"

namespace cm::aot::record_list {
inline void make_node(Call& call, bool first) {
    auto& c = call.cpu;
    call.block(first ? 0x10738d44 : 0x10738d80, 2);
    call.allocate(first ? 0x10738d4c : 0x10738d88);
    call.block(first ? 0x10738d4c : 0x10738d88, 2);
    c.set(28, c.r(3));
    call.record(c.r(28));
    if (c.r(28)) {
        call.block(first ? 0x10738d54 : 0x10738d90, 3);
        c.set({{4, c.r(30)}, {5, c.r(31)}});
        call.construct(first ? 0x10738d60 : 0x10738d9c);
    }
}

// Publish the allocated address, even on failure. Reread both ends
// through the live list: a write can change the next link we follow.
inline bool link_tail(Call& call, bool first) {
    auto& c = call.cpu;
    const List list{c.r(29)};
    if (first) {
        call.block(0x10738d60, 4);
        c.put32(list.first(), c.r(28));
        c.set(0, c.u32(list.first()));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) {
            call.block(0x10738d70, 2);
            return false;
        }
        call.block(0x10738d78, 2);
    } else {
        call.block(0x10738d9c, 6);
        c.set(3, c.u32(list.last()));
        c.put32(Node{c.r(3)}.successor(), c.r(28));
        c.set(4, c.u32(list.last()));
        c.set(3, c.u32(Node{c.r(4)}.successor()));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) {
            call.block(0x10738db4, 2);
            return false;
        }
        call.block(0x10738dbc, 4);
        c.put32(Node{c.r(3)}.predecessor(), c.r(4));
        c.set(3, c.u32(list.last()));
        c.set(0, c.u32(Node{c.r(3)}.successor()));
    }
    c.put32(list.last(), c.r(0));
    return true;
}

inline void append(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10738d10, services);
    auto& c = call.cpu;
    call.block(0x10738d10);
    c.set(0, c.lr());
    call.block(0x10738d14, 12);
    call.spill(31);
    c.set(31, c.r(5));
    call.spill(30);
    c.set(30, c.r(4));
    call.spill(29);
    c.set(29, c.r(3));
    call.spill(28);
    call.push(80);
    const auto count = c.i16(List{c.r(3)}.size_field());
    c.set(0, Word(count));
    c.compare(0, count, 0);
    make_node(call, count == 0);
    if (link_tail(call, count == 0)) {
        call.block(0x10738dcc, 5);
        const List list{c.r(29)};
        c.set(3, Word(c.i16(list.size_field())));
        c.set(0, c.r(3) + 1);
        c.put16(list.size_field(), c.r(0));
        c.set(3, c.u32(list.last()));
        c.set(3, c.u32(Node{c.r(3)}.payload()));
    } else {
        c.set(3, 0);
    }
    call.block(0x10738de0, 8);
    call.restore<28>(80);
}
} // namespace cm::aot::record_list

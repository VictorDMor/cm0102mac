#pragma once
#include "call.hpp"
#include "engine/records/list.hpp"

namespace cm::aot::record_list {
// The test reads the current payload, but the copy reads it again via
// the saved node. Keep both reads and advance before invoking append.
struct Selection {
    Node saved;
    bool present;
    explicit operator bool() const { return present; }
};

struct Source {
    Call& call;
    guest::Cpu& c;

    void rewind() {
        const List list{c.r(30)};
        c.set(0, c.u32(list.first()));
        c.put32(list.current(), c.r(0));
        c.set(5, c.u32(list.current()));
    }
    Selection take() {
        call.block(0x10739090, 3);
        const List list{c.r(30)};
        c.set(4, c.u32(list.current()));
        const Node node{c.r(4)};
        c.compare_logical(0, node.address, 0);
        if (node) {
            call.block(0x1073909c, 4);
            c.set(3, c.u32(node.payload()));
            c.set(0, c.u32(node.successor()));
            c.put32(list.current(), c.r(0));
        } else {
            call.block(0x107390ac);
            c.set(3, 0);
        }
        call.block(0x107390b0, 2);
        c.compare_logical(0, c.r(3), 0);
        return {Node{c.r(5)}, c.r(3) != 0};
    }
};

struct Destination {
    Call& call;
    guest::Cpu& c;

    void clear() {
        for (;;) {
            call.block(0x10739048, 3);
            c.set(3, c.u32(List{c.r(29)}.first()));
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) break;
            call.block(0x10739038, 3);
            c.set(31, c.u32(Node{c.r(3)}.successor()));
            call.destroy(0x10739044);
            call.block(0x10739044);
            c.put32(List{c.r(29)}.first(), c.r(31));
        }
        call.block(0x10739054, 9);
        const List list{c.r(29)};
        c.set(0, 0);
        c.put16(list.size_field(), 0);
        c.put32(list.first(), 0);
        c.put32(list.last(), 0);
        c.put32(list.current(), 0);
    }
    void append(Selection record) {
        call.block(0x1073907c, 4);
        c.set(4, c.u32(record.saved.payload()));
        c.set(3, c.r(29));
        c.set(5, Word(c.i16(record.saved.size_field())));
        call.append(0x1073908c);
        call.block(0x1073908c);
        c.set(5, c.u32(List{c.r(30)}.current()));
    }
};

inline void assign(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10739010, services);
    auto& c = call.cpu;
    call.block(0x10739010, 9);
    call.save_list();
    Source source{call, c};
    Destination destination{call, c};
    engine::records::assign(destination, source);
    call.block(0x107390b8, 7);
    call.restore<29>(80);
}
} // namespace cm::aot::record_list

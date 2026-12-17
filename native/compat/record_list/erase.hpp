#pragma once
#include "call.hpp"
#include "engine/records/list.hpp"

namespace cm::aot::record_list {
// The splice is shared between removal by value and removal by node.
// The latter uses the two argument registers until the destruction call.
template <bool ByValue> struct Links {
    static constexpr Word base = ByValue ? 0x10738ea0 : 0x10738f5c;
    static constexpr unsigned scratch = ByValue ? 3 : 5;
    Call& call;
    guest::Cpu& c;
    List list;
    Node node;

    bool at_head() {
        if constexpr (ByValue) call.block(base, 3);
        c.set(0, c.u32(list.first()));
        c.compare_logical(0, node.address, c.r(0));
        return node.address == c.r(0);
    }
    void advance_head() {
        call.block(base + 0x0c, 3);
        c.set(0, c.u32(node.successor()));
        c.put32(list.first(), c.r(0));
    }
    void join_predecessor() {
        call.block(base + 0x18, 3);
        c.set(0, c.u32(node.successor()));
        c.set(scratch, c.u32(node.predecessor()));
        c.put32(Node{c.r(scratch)}.successor(), c.r(0));
    }
    bool at_tail() {
        call.block(base + 0x24, 3);
        c.set(0, c.u32(list.last()));
        c.compare_logical(0, node.address, c.r(0));
        return node.address == c.r(0);
    }
    void retreat_tail() {
        call.block(base + 0x30, 3);
        c.set(0, c.u32(node.predecessor()));
        c.put32(list.last(), c.r(0));
    }
    void join_successor() {
        call.block(base + 0x3c, 3);
        c.set(0, c.u32(node.predecessor()));
        c.set(scratch, c.u32(node.successor()));
        c.put32(Node{c.r(scratch)}.predecessor(), c.r(0));
    }
    void decrement() {
        call.block(base + 0x48, 6);
        c.set(scratch, Word(c.i16(list.size_field())));
        c.set(0, c.r(scratch) - 1);
        c.put16(list.size_field(), c.r(0));
    }
    bool at_cursor() {
        c.set(scratch, c.u32(list.current()));
        c.compare_logical(0, node.address, c.r(scratch));
        return node.address == c.r(scratch);
    }
    void advance_cursor() {
        call.block(base + 0x60, 2);
        c.set(0, c.u32(node.successor()));
        c.put32(list.current(), c.r(0));
    }
    void erase() {
        engine::records::unlink(*this);
        call.block(base + 0x68, 3);
        c.set(3, node.address);
        call.destroy(base + 0x74);
    }
};

inline void erase_node(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10738f50, services);
    auto& c = call.cpu;
    call.block(0x10738f50, 6);
    c.set(0, c.lr());
    call.push(64);
    Links<false>{call, c, List{c.r(3)}, Node{c.r(4)}}.erase();
    call.block(0x10738fd0, 5);
    c.set(3, 1);
    call.restore<32>(64);
}

struct Search {
    Call& call;
    guest::Cpu& c;

    void select(Word address) {
        c.set(31, address);
        call.block(0x10738f24, 2);
        c.compare_logical(0, address, 0);
    }
    // Unlike the public list cursor, this private walk lives in r31
    // across each comparison. Reload it before advancing or unlinking.
    Node current() const { return Node{c.r(31)}; }
    void start() { select(c.u32(List{c.r(3)}.first())); }
    void advance() {
        call.block(0x10738f20);
        select(c.u32(current().successor()));
    }
    bool matches() {
        call.block(0x10738e88, 4);
        c.set(3, c.u32(current().payload()));
        c.set(4, c.r(30));
        c.set(5, Word(c.i16(current().size_field())));
        call.compare(0x10738e98);
        call.block(0x10738e98, 2);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return c.r(3) == 0;
    }
    void erase() { Links<true>{call, c, List{c.r(29)}, current()}.erase(); }
};

inline void erase_first(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10738e60, services);
    auto& c = call.cpu;
    call.block(0x10738e60, 10);
    call.save_list();
    Search items{call, c};
    const bool erased = engine::records::erase_first(items);
    if (erased)
        call.block(0x10738f14, 2);
    else
        call.block(0x10738f2c);
    c.set(3, erased);
    call.block(0x10738f30, 7);
    call.restore<29>(80);
}
} // namespace cm::aot::record_list

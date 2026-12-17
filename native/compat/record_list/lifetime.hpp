#pragma once
#include "layout.hpp"
#include "compat/utility_object/lifetime.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::record_list {
using utility_object::Lifetime;

inline void construct_node(Lifetime& call) {
    auto& c = call.cpu;
    call.begin();
    call.preserve(31);
    call.preserve(30);
    call.tick().set(30, c.r(5));
    call.tick().set(31, Word(std::int16_t(c.r(30))));
    call.preserve(29);
    call.tick().set(29, c.r(4));
    call.preserve(28);
    call.tick().set(28, c.r(3));
    call.publish_link();
    call.tick().set(0, 0);
    call.frame(80);

    call.tick().put32(Node{c.r(3)}.predecessor(), c.r(0));
    call.tick().put32(Node{c.r(3)}.successor(), c.r(0));
    call.tick().set(3, c.r(31));
    call.storage<0x107735f0>();
    // The copy uses the signed length and the published address, even
    // when allocation failed or the short overlaps another live word.
    call.tick().put32(Node{c.r(28)}.payload(), c.r(3));
    call.tick().set(4, c.r(29));
    call.tick().set(5, c.r(31));
    call.tick().put16(Node{c.r(28)}.size_field(), c.r(30));
    call.tick().set(3, c.u32(Node{c.r(28)}.payload()));
    auto& s = call.tick().s;
    call.library<0x10739ef0, try_modern_memory_primitives, memory_primitives_entries>(
        0x10738b78, s.memory_primitives_original, s.memory_primitives_entry_original,
        s.memory_primitives_original_resume, s.memory_primitives_observer);
    call.return_object<28>(0x10738b78, 80);
}

inline void destroy_node(Lifetime& call) {
    auto& c = call.cpu;
    if (call.enter_destructor()) {
        call.tick().set(3, c.u32(Node{c.r(30)}.payload()));
        call.storage<0x10773610>();
        call.test_deletion(31);
        call.delete_if_positive(30);
    }
    call.return_object<30>(0x10738bd8, 64);
}

inline void construct_list(Lifetime& call) {
    auto& c = call.cpu;
    call.tick().set(0, 0);
    call.tick().put32(List{c.r(3)}.first(), c.r(0));
    call.tick().put32(List{c.r(3)}.last(), c.r(0));
    call.tick().put32(List{c.r(3)}.current(), c.r(0));
    call.tick().put16(List{c.r(3)}.size_field(), c.r(0));
    call.tick().finish();
}

// The next link outlives the node, but only becomes the list head
// after destruction returns. A fault must leave the old head in place.
template <unsigned Owner> void drain(Lifetime& call) {
    constexpr Word loop = Owner == 29 ? 0x10738c58 : 0x10738cd0;
    auto& c = call.cpu;
    call.branch(loop);
    for (;;) {
        call.tick().set(3, c.u32(List{c.r(Owner)}.first()));
        call.tick().compare_logical(0, c.r(3), 0);
        if (!c.r(3)) {
            call.tick();
            return;
        }
        call.branch(loop - 16);
        call.tick().set(31, c.u32(Node{c.r(3)}.successor()));
        call.tick().set(4, 1);
        call.child(0x10738ba0);
        call.tick().put32(List{c.r(Owner)}.first(), c.r(31));
    }
}

inline void destroy_list(Lifetime& call) {
    if (call.enter_destructor<29>()) {
        drain<29>(call);
        call.test_deletion(30);
        call.delete_if_positive(29);
    }
    call.return_object<29>(0x10738c74, 80);
}

inline void clear_list(Lifetime& call) {
    auto& c = call.cpu;
    call.begin();
    call.preserve(31);
    call.preserve(30);
    call.tick().set(30, c.r(3));
    call.publish_link();
    call.frame(64);
    drain<30>(call);
    call.tick().set(0, 0);
    call.tick().put16(List{c.r(30)}.size_field(), c.r(0));
    call.tick().put32(List{c.r(30)}.first(), c.r(0));
    call.tick().put32(List{c.r(30)}.last(), c.r(0));
    call.tick().put32(List{c.r(30)}.current(), c.r(0));
    call.leave<30>(64);
}
} // namespace cm::aot::record_list

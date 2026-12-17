#pragma once
#include "lifetime.hpp"
#include "tree_mutation_adapter.hpp"

namespace cm::aot::utility_object {
struct Descriptor {
    Word address;
    Word root() const { return address; }
    Word compare() const { return address + 4; }
    Word dispose() const { return address + 8; }
    Word count() const { return address + 12; }
};

inline void construct_descriptor(Lifetime& call) {
    auto& c = call.cpu;
    call.tick().set(0, 0);
    call.tick().put32(Descriptor{c.r(3)}.root(), c.r(0));
    call.tick().put32(Descriptor{c.r(3)}.compare(), c.r(4));
    call.tick().put32(Descriptor{c.r(3)}.dispose(), c.r(5));
    call.tick().put32(Descriptor{c.r(3)}.count(), c.r(0));
    call.tick().finish();
}

inline void destroy_descriptor(Lifetime& call) {
    if (call.enter_destructor()) {
        call.child(0x1074dfc0);
        call.test_deletion(31);
        call.delete_if_positive(30);
    }
    call.return_object<30>(0x1074df14, 64);
}

inline void reset_descriptor(Lifetime& call) {
    auto& c = call.cpu;
    call.begin();
    call.preserve(31);
    call.tick().set(31, c.r(3));
    call.tick().set(5, 0);
    call.publish_link();
    call.frame(64);
    call.tick().set(4, c.u32(Descriptor{c.r(3)}.dispose()));
    call.child(0x1074e000);
    // The tree owner controls the root and the callback. Reset only
    // the count after the entire cleanup has returned.
    call.tick().set(0, 0);
    call.tick().put32(Descriptor{c.r(31)}.count(), c.r(0));
    call.leave<31>(64);
}

inline void clear_descriptor(Lifetime& call) {
    auto& c = call.cpu;
    call.begin();
    call.tick().set(6, c.r(5));
    call.publish_link();
    call.tick().set(0, c.r(4));
    call.tick().set(5, c.r(0));
    call.frame(64);
    call.tick().set(4, c.u32(Descriptor{c.r(3)}.root()));
    const auto& diagnostics = tree_mutation_diagnostics(static_cast<const State&>(c.s));
    call.invoke<try_modern_tree_mutation>(0x1074ea30, !diagnostics.observer);
    call.leave<32>(64);
}
} // namespace cm::aot::utility_object

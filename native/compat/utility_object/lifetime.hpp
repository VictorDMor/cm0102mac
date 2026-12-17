#pragma once
#include "call.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::utility_object {
using Word = std::uint32_t;

// The utility ABI exposes every partial save, write and restore on a
// budget stop. Keep its checkpoints separate from the object layouts.
class Lifetime final : public ObjectCall {
    Word next;

public:
    Lifetime(State& s, Word entry, SemanticDependencyDispatch* port) : ObjectCall(s, entry, port), next(entry) {}

    guest::Cpu& tick() {
        cpu.s.step(next);
        next += 4;
        return cpu;
    }
    void branch(Word destination) {
        tick();
        next = destination;
    }
    void begin() { tick().set(0, cpu.lr()); }
    void preserve(unsigned reg) {
        tick();
        spill(reg);
    }
    void publish_link() {
        tick();
        save_link();
    }
    void frame(Word bytes) {
        tick();
        allocate_frame(bytes);
    }
    template <unsigned First> void leave(Word bytes) {
        restore_frame<First>(bytes, [this] { tick(); });
    }
    template <unsigned First> void return_object(Word epilogue, Word bytes) {
        next = epilogue;
        tick().set(3, cpu.r(First));
        leave<First>(bytes);
    }

    // Only lists need the extra save for the next node. A store may
    // alter the condition register before the null check.
    template <unsigned Owner = 30> bool enter_destructor() {
        static_assert(Owner == 30 || Owner == 29);
        begin();
        if constexpr (Owner == 29) preserve(31);
        preserve(Owner + 1);
        tick().set(Owner + 1, cpu.r(4));
        preserve(Owner);
        tick().set(Owner, cpu.r(3));
        record(cpu.r(Owner));
        publish_link();
        frame(Owner == 29 ? 80 : 64);
        tick();
        return !(cpu.cr(0) & 2);
    }

    // The deleting argument is a signed short. The buffer destructor
    // also clears its payload between the test and the branch.
    void test_deletion(unsigned flag) {
        tick().set(0, Word(std::int16_t(cpu.r(flag))));
        record(cpu.r(0));
    }
    void delete_if_positive(unsigned owner) {
        tick();
        if (cpu.cr(0) & 10) return;
        tick().set(3, cpu.r(owner));
        storage<0x107735a0>();
    }
    template <Word Target> void storage() {
        auto& s = tick().s;
        library<Target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            next, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    template <auto Owner> void invoke(Word target, bool selected = true) {
        tick();
        member<Owner>(target, next, selected);
    }
    void child(Word target) { invoke<try_modern_utility_object>(target); }
};
} // namespace cm::aot::utility_object

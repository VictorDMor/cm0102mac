#pragma once
#include "layout.hpp"
#include "compat/utility_object/call.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "record_list_adapter.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::record_list {
class Call final : public utility_object::ObjectCall {
public:
    using ObjectCall::ObjectCall;

    // Preserve the recorded writer PCs and bounded execution, including
    // malformed chains with no null terminator. Charges match page runs.
    void block(Word first, Word count = 1) {
        cpu.s.step(first);
        if (count > 1) cpu.s.charge(count - 1);
    }

    // Erase by value and assignment share the same caller saves.
    void save_list() {
        cpu.set(0, cpu.lr());
        spill(31);
        spill(30);
        cpu.set(30, cpu.r(4));
        spill(29);
        cpu.set(29, cpu.r(3));
        push(80);
    }

    void allocate(Word back) {
        auto& s = cpu.s;
        cpu.set(3, Node::bytes);
        library<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    void compare(Word back) {
        auto& s = cpu.s;
        library<0x10778390, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
            s.memory_primitives_observer);
    }
    void construct(Word back) { member<try_modern_utility_object>(0x10738b20, back); }
    void destroy(Word back) {
        cpu.set(4, 1);
        member<try_modern_utility_object>(0x10738ba0, back);
    }
    void append(Word back) {
        const auto& diagnostics = record_list_diagnostics(static_cast<const State&>(cpu.s));
        constexpr Word entry = 0x10738d10;
        // Only the page may consume a pending one-shot resume.
        member<try_modern_record_list>(entry, back, !diagnostics.observer && diagnostics.resume != entry);
    }
};
} // namespace cm::aot::record_list

#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::ruling_body {
template <Word Entry> inline void storage(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<Entry, try_modern_allocator, allocator_entries>(back, s.allocator_original, s.allocator_entry_original,
                                                                 s.allocator_original_resume, s.allocator_observer);
}
template <Word Entry> inline void bytes(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<Entry, try_modern_memory_primitives, memory_primitives_entries>(
        back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
        s.memory_primitives_observer);
}
} // namespace cm::aot::ruling_body

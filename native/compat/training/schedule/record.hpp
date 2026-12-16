#pragma once
#include "../call.hpp"
#include "memory_primitives_adapter.hpp"
#include "engine/training/schedule_file.hpp"

namespace cm::aot::training::schedule {
using Record = ScheduleRecord;
namespace file = rules::schedule_file;
inline constexpr int literals = -0x4c6c, weights = -0x4c68, cases = -0x4c64;
inline constexpr AlertText alert_text{0x1b4, 0x1ca, 0x1d7};
static_assert(Record::size == rules::archive::schedules.stride);
static_assert(Record::header + file::header.block.bytes() == Record::saved);

inline void clear_bytes(Call& call, Word address, Word count, Word back) {
    auto& s = call.cpu.s;
    call.cpu.set({{3, address}, {4, 0}, {5, count}});
    call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
        back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
        s.memory_primitives_observer);
}
} // namespace cm::aot::training::schedule

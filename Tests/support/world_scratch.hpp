#pragma once
#include "aot_runtime.hpp"

// Mapping over an existing range extends it without erasing its data.
// ref-week already has live words at 0x60000000. Keep fixture records
// out of all captured ranges, including partial overlaps.
namespace cm::checks {
inline constexpr std::uint32_t world_scratch = 0x55000000;
inline void map_world_scratch(cm::aot::State& s, std::uint32_t base, std::uint32_t bytes) {
    const auto end = std::uint64_t(base) + bytes;
    for (const auto& [start, size] : s.memory.mapped_ranges())
        if (start < end && start + size > base)
            throw std::runtime_error("World test scratch overlaps mapped data");
    s.memory.map(base, bytes);
}
} // namespace cm::checks

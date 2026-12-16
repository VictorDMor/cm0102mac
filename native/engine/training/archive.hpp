#pragma once
#include "coaching.hpp"

namespace cm::engine::training::archive {

enum class Section { assignments, week, schedules, capacity, positions, coaches };
enum class Error {
    stream,
    open,
    allocate_players,
    assignments,
    week,
    schedules,
    capacity,
    allocate_positions,
    positions,
    coaches
};

struct Block {
    std::uint32_t stride, count;
    [[nodiscard]] constexpr std::uint32_t bytes() const { return stride * count; }
    constexpr bool operator==(const Block&) const = default;
};
inline constexpr Block week{2, 1}, schedules{152, schedule_count}, capacity{4, 1},
    coaches{12, manager_count * coach_count};
[[nodiscard]] constexpr Block rows(std::uint32_t count) {
    return {8, count};
}

// The on-disk field is capacity, not usage. Loading copies it into
// both fields. Saving tests the actual table pointer independently.
// On failure the live allocation, partial records and stream stay open.
template <bool Loading, class File> constexpr bool transfer(File& file) {
    if (!file.present()) return file.fail(Error::stream);
    if (!file.open()) return file.fail(Error::open);
    if constexpr (Loading)
        if (!file.allocate_players()) return file.fail(Error::allocate_players);
    if (!file.assignments()) return file.fail(Error::assignments);
    if (!file.fixed(Section::week, week)) return file.fail(Error::week);
    if (!file.fixed(Section::schedules, schedules)) return file.fail(Error::schedules);
    if (!file.fixed(Section::capacity, capacity)) return file.fail(Error::capacity);
    if constexpr (Loading) {
        file.restore_usage();
        if (file.capacity()) {
            if (!file.allocate_positions()) return file.fail(Error::allocate_positions);
            if (!file.positions()) return file.fail(Error::positions);
        }
    } else if (file.has_table() && !file.positions())
        return file.fail(Error::positions);
    if (!file.fixed(Section::coaches, coaches)) return file.fail(Error::coaches);
    file.close();
    return true;
}
} // namespace cm::engine::training::archive

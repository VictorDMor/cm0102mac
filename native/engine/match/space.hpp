#pragma once

#include <cstdint>

namespace cm::engine::match {

inline constexpr unsigned squad_size = 20;

// A player with a non-negative position participates in a scan. Only the
// eleven normal positions have a table entry. Other positions get role zero.
inline constexpr std::int8_t last_role_slot = 10;

[[nodiscard]] constexpr bool on_pitch(std::int8_t position) noexcept { return position >= 0; }
[[nodiscard]] constexpr bool has_role_slot(std::int8_t position) noexcept {
    return on_pitch(position) && position <= last_role_slot;
}

// The side provides a live player view. Check the position before querying
// the role, and read restrictions and distances only as the decision needs them.
[[nodiscard]] constexpr double nearest_distance(const auto& side, bool include_restricted) {
    double nearest = side.initial_distance();
    for (unsigned n = 0; n < squad_size; ++n) {
        const auto player = side.player(n);
        if (!on_pitch(player.position()) || (player.role() & 1)) continue;
        if (!include_restricted && player.restricted()) continue;
        const double there = player.distance();
        if (side.same_cell() == there) return side.occupied_distance();
        if (there < nearest) nearest = there;
    }
    return nearest;
}

// This scan excludes exactly role 1. Other odd roles can contribute.
[[nodiscard]] constexpr unsigned nearby_player_count(const auto& side, bool include_restricted) {
    unsigned count = 0;
    for (unsigned n = 0; n < squad_size; ++n) {
        const auto player = side.player(n);
        if (!on_pitch(player.position()) || player.role() == 1) continue;
        if (!include_restricted && player.restricted()) continue;
        const double there = player.distance();
        if (side.same_cell() == there) count += 3;
        else if (there <= side.range()) ++count;
    }
    return count;
}

// The boundary lies one column beyond the last eligible defender. A side
// that has pushed forward still has a limit at its half of the centre.
struct DefensiveEnd {
    std::uint8_t centre;
    int direction;

    [[nodiscard]] constexpr bool further_back(int column_order) const noexcept {
        return direction > 0 ? column_order > 0 : column_order < 0;
    }
    [[nodiscard]] constexpr std::uint8_t beyond(std::uint8_t column) const noexcept {
        return std::uint8_t(column + direction);
    }
};

inline constexpr DefensiveEnd low_end{5, -1}, high_end{6, 1};

} // namespace cm::engine::match

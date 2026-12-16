#pragma once
#include "adjustments.hpp"
#include "schedules.hpp"
#include <array>

namespace cm::engine::training {
enum class Preset : std::int8_t {
    all = -1,
    recovery,
    general,
    fitness,
    shooting,
    skill,
    tactics,
    goalkeeping,
    blank,
    custom
};
using Intensities = std::array<std::int8_t, adjustment_count>;

// Rows follow preset order. Columns follow training areas, with tactics
// immediately after fitness. The all-players and custom views have no row.
inline constexpr std::array<Intensities, 8> preset_levels{{
    {0, 0, 0, 0, 0},
    {25, 25, 25, 25, 0},
    {50, 10, 10, 10, 0},
    {10, 10, 50, 10, 0},
    {10, 10, 10, 50, 0},
    {10, 50, 10, 10, 0},
    {10, 10, 0, 10, 50},
    {0, 0, 0, 0, 0},
}};
inline constexpr std::array<std::int8_t, 4> selectable_levels{0, 10, 25, 50};

[[nodiscard]] constexpr bool has_preset(Preset type) {
    return std::uint8_t(type) < preset_levels.size();
}

// After a direct slot mismatch, only the recovery schedule needs the
// injury service. Explicitly assigned players always bypass that query.
enum class Membership { include, check_injury, exclude };
[[nodiscard]] constexpr Membership other_group(Preset type) {
    if (type == Preset::all) return Membership::include;
    if (type == Preset::recovery) return Membership::check_injury;
    return Membership::exclude;
}

// Add the five separately truncated contributions with word wraparound.
// Only the signed low half is capped. Negative values have no lower bound
// before the final signed byte conversion.
struct Workload {
    static constexpr std::int16_t maximum = 100;
    std::uint32_t total = 0;
    constexpr void include(std::uint32_t contribution) { total += contribution; }
    [[nodiscard]] constexpr std::int16_t points() const { return std::int16_t(total); }
    [[nodiscard]] constexpr std::int16_t capped() const { return points() < maximum ? points() : maximum; }
    [[nodiscard]] constexpr std::int8_t value() const { return std::int8_t(capped()); }
};
} // namespace cm::engine::training

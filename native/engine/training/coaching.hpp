#pragma once
#include "schedules.hpp"
#include "adjustments.hpp"
#include <algorithm>
#include <cstdint>

namespace cm::engine::training {

inline constexpr unsigned coach_count = coach_groups, coaching_areas = adjustment_count;
inline constexpr int standard_coaching = 100, minimum_coaching = 50;

// A vacant row has no attributed score. A zero for the selected area
// does not even contribute to the divisor. Negative bytes do count.
struct Coaching {
    int total = 0;
    unsigned contributors = 0;

    constexpr void include(std::int8_t score) {
        if (score) {
            total += score;
            ++contributors;
        }
    }

    [[nodiscard]] static constexpr int rating(std::int16_t scaled) {
        return scaled < minimum_coaching ? minimum_coaching : scaled;
    }
};

// Fitness reverses the secondary trait on a 1..20 scale. Only the
// final average wraps to a signed byte, not the reversed trait.
[[nodiscard]] constexpr std::int8_t paired_score(std::int8_t primary, std::int8_t secondary, bool reverse) {
    return std::int8_t((primary + (reverse ? 21 - secondary : secondary)) / 2);
}
[[nodiscard]] constexpr std::int8_t combined_score(std::int8_t first, std::int8_t second, std::int8_t third) {
    return std::int8_t((first + second + third) / 3);
}
[[nodiscard]] constexpr std::uint8_t assigned_score(std::int8_t divided) {
    return std::uint8_t(std::clamp<int>(divided, 1, 20));
}
} // namespace cm::engine::training

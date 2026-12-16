#pragma once
#include <algorithm>
#include <cstdint>

namespace cm::engine::training {

inline constexpr std::uint32_t review_condition = 0x8000;

[[nodiscard]] constexpr int gained_proficiency(std::int8_t after_increment) {
    return std::min<int>(20, after_increment);
}
[[nodiscard]] constexpr bool forget_position(std::int8_t after_decrement) {
    return after_decrement < 1;
}
[[nodiscard]] constexpr int review_adjustment(std::int8_t previous) {
    return std::clamp<int>(previous - 5, -100, 100);
}

// A difficult position can trigger a review independently of aptitude.
// Test attitude and fitness only after one of the two triggers succeeds.
template <class Trials> constexpr bool should_review(Trials& trials) {
    const auto ability = trials.aptitude();
    const auto difficulty = trials.progress();
    if (!(difficulty > 50 && trials.difficult(difficulty)) &&
        !(std::int8_t(ability) < 12 && trials.low_aptitude(std::int8_t(ability))))
        return false;
    const auto trait = trials.trait();
    return trait < 15 && trials.unwilling(trait) && trials.fit();
}
} // namespace cm::engine::training

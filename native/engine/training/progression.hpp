#pragma once
#include <cstdint>

namespace cm::engine::training {

// The weekly update is keyed by the signed day number. Day zero also
// advances the counter. Negative dates use the same divisibility rule.
[[nodiscard]] constexpr std::int32_t day_remainder(std::int16_t day) {
    return day % 7;
}
[[nodiscard]] constexpr std::uint16_t following_week(std::uint16_t week) {
    return std::uint16_t(week + 1);
}

// The two tests in the daily update compare the current adjustment to
// these signed limits. Each division rounds towards zero.
[[nodiscard]] constexpr std::int8_t lower_limit(std::int8_t trait) {
    return std::int8_t(trait / 3 - 6);
}
[[nodiscard]] constexpr std::int8_t upper_limit(std::int8_t trait) {
    return std::int8_t(trait / 3);
}

// The sort callback returns the entire wrapping difference. Equal keys
// delimit the matching range on either side of a binary search hit.
[[nodiscard]] constexpr std::uint32_t key_difference(std::uint32_t a, std::uint32_t b) {
    return a - b;
}
} // namespace cm::engine::training

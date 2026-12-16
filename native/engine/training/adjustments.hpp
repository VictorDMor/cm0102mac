#pragma once
#include <cstdint>

namespace cm::engine::training {

inline constexpr unsigned adjustment_count = 5;

// Each change occupies four signed bits. Undoing -8 therefore needs
// the full byte +8, before packing the next change.
[[nodiscard]] constexpr std::int8_t change(std::uint8_t packed, bool first) {
    const auto nibble = first ? packed >> 4 : packed & 15;
    return std::int8_t((nibble ^ 8) - 8);
}

[[nodiscard]] constexpr std::uint8_t replace_change(std::uint8_t packed, bool first, std::int32_t delta) {
    const auto value = std::uint32_t(delta) & 15;
    return std::uint8_t(first ? (packed & 15) | (value << 4) : (packed & 0xf0) | value);
}

[[nodiscard]] constexpr std::int8_t attribute_difference(std::uint32_t current, std::uint32_t base) {
    return std::int8_t(current - base);
}
} // namespace cm::engine::training

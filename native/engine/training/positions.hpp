#pragma once
#include <cstdint>

namespace cm::engine::training {

// Position training is keyed by the person's number. The quick test
// belongs to the player, whose number can be different.
inline constexpr std::uint8_t position_bit = 8;
inline constexpr std::uint32_t growth = 10;

[[nodiscard]] constexpr bool needs_training(std::uint16_t positions, std::uint16_t requested) {
    return (positions & requested) == 0;
}
[[nodiscard]] constexpr bool has_positions(std::uint8_t flags) {
    return (flags & position_bit) != 0;
}
[[nodiscard]] constexpr std::uint8_t mark_positions(std::uint8_t flags) {
    return flags | position_bit;
}
[[nodiscard]] constexpr bool developed(std::int8_t progress) {
    return progress > 50;
}
[[nodiscard]] constexpr bool inactive(std::int8_t progress) {
    return progress == 0;
}

struct PositionGroup {
    std::uint16_t mask, none;
    [[nodiscard]] constexpr std::uint16_t target(std::uint16_t request) const { return request & mask; }
    [[nodiscard]] constexpr std::uint16_t clear(std::uint16_t request) const { return request & ~mask; }
    [[nodiscard]] constexpr bool can_add(std::uint16_t requested) const { return requested != 0 && requested != none; }
};
inline constexpr PositionGroup positions{0x207f, 0x2000}, sides{0x4a80, 0x4000};

[[nodiscard]] constexpr bool change_direction(bool selected, std::int8_t progress) {
    return selected ? progress < 0 : progress > 0;
}

} // namespace cm::engine::training

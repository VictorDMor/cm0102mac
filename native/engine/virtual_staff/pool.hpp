#pragma once
#include <array>
#include <cstdint>

namespace cm::engine::virtual_staff {
// Two 25-place rosters per match. Match slots -2 and -3 name the
// two spare pairs before the independent per-club reservations.
inline constexpr int side_size = 25;
inline constexpr int shared_pair = 16;
inline constexpr int club_slots = (shared_pair + 2) * 2;

enum class Reservation { assign, leave, report };
struct Block {
    Reservation action;
    int offset = 0;
};
constexpr Block block(std::int16_t index, bool match, bool home) {
    if (!match) {
        if (index < 0) return {Reservation::report};
        return {Reservation::assign, (index + club_slots) * side_size};
    }
    if (index == -2)
        index = shared_pair;
    else if (index == -3)
        index = shared_pair + 1;
    else if (index < 0)
        return {Reservation::leave};
    return {Reservation::assign, (2 * index + !home) * side_size};
}

constexpr std::int16_t reservation_index(std::uint32_t count, std::uint32_t first) {
    return std::int16_t(count - first - 1);
}

// A signed difference below 25 ends the whole scan. This includes
// records before the destination, even if a later player would move.
constexpr bool move_required(std::uint32_t distance) {
    return std::int32_t(distance) >= side_size;
}

inline constexpr std::array<std::uint8_t, 24> defaults{4, 4, 4, 8, 4, 8, 4, 8, 6, 4, 4, 12,
                                                       4, 8, 4, 8, 2, 2, 2, 4, 2, 4, 2, 4};
} // namespace cm::engine::virtual_staff

#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>

namespace cm::engine::match::venue {
using Flags = std::uint32_t;
inline constexpr Flags exclude_national = 2;
inline constexpr Flags national_ground = 4;
inline constexpr Flags proximity = 8;
inline constexpr Flags assigned = 16;
inline constexpr Flags crowd = 32;
inline constexpr Flags rotation = 0x7fc0;

// In an event with two hosts, the even and odd rotation positions
// belong to different countries. The second country's flags win ties.
struct HostOrder {
    Flags mode;
    bool first_country;
    bool retry;
};
constexpr HostOrder cohosts(Flags flags) {
    if (const auto even = flags & 0x2a80)
        return {64u << ((std::countr_zero(even) - 7) / 2), false, true};
    if (const auto odd = flags & 0x5540) {
        const auto slot = (std::countr_zero(odd) - 6) / 2;
        return {slot == 0 ? national_ground : 32u << slot, true, true};
    }
    return {flags, false, false};
}

constexpr Flags retry_mode(Flags mode) {
    return (mode & 0x3c0) && std::has_single_bit(mode) ? mode << 4 : mode;
}

constexpr bool in_rotation(Flags flags, unsigned considered) {
    return (flags & (64u << (considered % 9))) != 0;
}

constexpr bool eligible(Flags flags, bool national) {
    return national ? !(flags & (exclude_national | rotation))
                    : (flags & rotation) || !(flags & national_ground);
}

// Estimates for neutral venues use the clubs' usual crowds. Above
// 40,000 the larger individual crowd sets the target (with the original
// signed, wrapping sum and half-sum floor).
constexpr std::int32_t domestic_target(std::int32_t a, std::int32_t b) {
    const auto sum = std::int32_t(std::uint32_t(a) + std::uint32_t(b));
    return sum > 40000 ? std::max({sum / 2, a, b}) : std::max(5000, sum);
}
} // namespace cm::engine::match::venue

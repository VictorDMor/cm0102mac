#pragma once

#include <algorithm>
#include <cstdint>

namespace cm::engine::setup {
// The original narrows the new rating to a signed byte before writing
// the 16-bit club field. Retain this even for samples above 126.
constexpr std::int16_t missingReputation(std::int32_t sample) {
    return std::int8_t(sample + 1);
}

struct AttendanceDefaults {
    std::int16_t reputation;
    bool national;

    constexpr int square() const { return int(reputation) * reputation; }
    constexpr int average() const { return std::max(250, square() / (national ? 1000 : 2000)); }
    constexpr int minimum() const {
        return national ? std::max(750, square() / 3350) : std::max(75, square() / 10000);
    }
    constexpr int maximumBase() const {
        return national ? std::max(3250, square() / 500) : std::max(12500, square() / 1000);
    }
};
} // namespace cm::engine::setup

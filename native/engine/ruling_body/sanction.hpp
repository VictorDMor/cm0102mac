#pragma once
#include <array>
#include <cstdint>

namespace cm::engine::ruling_body {
// A dismissal can come before any caution or after the first one.
// Two cautions are handled by the national rulebook.
struct Dismissal {
    std::uint8_t cautions;
    constexpr bool has_reason() const { return cautions <= 1; }
};

enum class Unit { matches, days };
struct Term {
    int units;
    int boundary; // last threshold examined, or zero for a proportional award
    bool issued;
    constexpr int amount(Unit unit) const { return unit == Unit::days ? units * 7 : units; }
};

struct Sanction {
    std::int8_t reason;
    constexpr bool supported() const { return reason >= 9 && reason <= 12; }
    constexpr bool proportional() const { return reason == 11 || reason == 12; }
    constexpr int weight() const { return reason == 11 ? 8 : 28; }
    constexpr int base() const { return reason == 11 ? 4 : 12; }

    // Preserve truncation toward zero. Days use the full number of weeks
    // before conversion, while the match count occupies just one byte.
    constexpr Term assess(std::int8_t severity) const {
        if (!supported()) return {};
        if (proportional()) return {base() + severity * weight() / 20, 0, true};
        if (reason == 9) return by_band(severity, std::array{3, 8, 15});
        return by_band(severity, std::array{3, 5, 9, 13, 17});
    }

private:
    static constexpr Term by_band(int value, const auto& limits) {
        int matches = 0;
        for (int limit : limits) {
            if (value < limit) return {matches, limit, matches > 0};
            ++matches;
        }
        return {matches, limits.back(), true};
    }
};
} // namespace cm::engine::ruling_body

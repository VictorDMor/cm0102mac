#pragma once
#include "adjustments.hpp"
#include <algorithm>
#include <array>
#include <optional>

namespace cm::engine::training {

enum class Area : std::uint8_t { fitness, tactics, shooting, skill, goalkeeping };
enum class Scale { rating, underlying };

struct Adjustment {
    std::int8_t previous;
    std::int8_t increment;
    [[nodiscard]] constexpr int sum() const { return previous + increment; }

    // Rounding is applied on each side of the change. In particular,
    // going from -1 to +1 leaves the effective level unchanged.
    [[nodiscard]] constexpr int levels() const { return sum() / 2 - previous / 2; }
};

struct RatingScale {
    int minimum, maximum, multiplier;
    [[nodiscard]] constexpr std::int8_t apply(std::int8_t value, int levels) const {
        return std::int8_t(std::clamp(value + multiplier * levels, minimum, maximum));
    }
};
[[nodiscard]] constexpr RatingScale scale(Scale kind) {
    return kind == Scale::rating ? RatingScale{1, 20, 1} : RatingScale{-125, 125, 6};
}

enum class Kind { position, side };
struct Proficiency {
    Kind kind;
    unsigned index;
};
inline constexpr std::array<std::int16_t, 10> qualifications{1, 2, 4, 8, 16, 32, 64, 128, 512, 2048};

[[nodiscard]] constexpr std::optional<Proficiency> proficiency(std::int16_t mask) {
    for (unsigned i = 0; i < qualifications.size(); ++i) {
        if (qualifications[i] == mask) return Proficiency{i < 7 ? Kind::position : Kind::side, i};
    }
    return {};
}

[[nodiscard]] constexpr bool proficient(std::int8_t level) {
    return level >= 15;
}

// Count existing positions and sides once. Learning one raises its
// rating without increasing the count available for subsequent removals.
struct Proficiencies {
    unsigned positions = 0, sides = 0;
    constexpr unsigned& count(Kind kind) { return kind == Kind::position ? positions : sides; }
    [[nodiscard]] constexpr std::optional<std::int8_t> update(Kind kind, std::int8_t level) {
        if (proficient(level)) return 20;
        auto& left = count(kind);
        if (left <= 1) return {};
        --left;
        return 1;
    }
};
} // namespace cm::engine::training

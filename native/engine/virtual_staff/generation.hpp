#pragma once
#include "positions.hpp"

namespace cm::engine::virtual_staff {
inline constexpr int maximum_templates = 30000, maximum_attempts = 1000;
inline constexpr int strength_split = 5000;

constexpr std::uint16_t cohort(std::uint16_t year) {
    return year - year % 3;
}
constexpr std::uint8_t selection_flag(bool national, bool secondary) {
    return std::uint8_t((national ? 4 : 1) * (secondary ? 2 : 1));
}
constexpr bool template_fits(Position position, auto rating) {
    const auto natural_at = [&](Rating field) { return rating(field) >= natural; };
    using enum Position;
    switch (position) {
    case keeper:
        return rating(Rating::keeper) == 20;
    case left_back:
        return natural_at(Rating::defender) && natural_at(Rating::left);
    case right_back:
        return natural_at(Rating::defender) && natural_at(Rating::right);
    case centre_back:
        return natural_at(Rating::defender) && natural_at(Rating::central);
    case left_midfield:
        return natural_at(Rating::midfield) && natural_at(Rating::left);
    case centre_midfield:
        return natural_at(Rating::midfield) && natural_at(Rating::central);
    case right_midfield:
        return natural_at(Rating::midfield) && natural_at(Rating::right);
    case attacker:
        return natural_at(Rating::forward);
    case none:
        return false;
    }
    return false;
}

struct TemplateChoice {
    unsigned index, attempts;
    bool matched;
};

// A 15-bit draw names one of at most 30000 records. Even if none
// match, the final draw supplies a player. Never try an extra draw.
constexpr TemplateChoice select_template(Position position, unsigned count, auto draw, auto rating) {
    for (unsigned attempt = 1;; ++attempt) {
        const unsigned index = draw() * count / 32768;
        const bool match = template_fits(position, [&](Rating field) { return rating(index, field); });
        if (match || attempt == maximum_attempts) return {index, attempt, match};
    }
}
// Different parts of the two curves use integer division and a
// single rounded conversion. The caller supplies the floating terms.
constexpr int strength(bool national, int value, auto from_ratio, auto from_product) {
    if (national) return value > strength_split ? value / 100 + 40 : from_product();
    return value > strength_split ? from_ratio() : value / 25 - 100;
}
} // namespace cm::engine::virtual_staff

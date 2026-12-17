#pragma once
#include <cstdint>

namespace cm::engine::virtual_staff {
enum class Position : std::int8_t {
    none = -1,
    keeper,
    left_back,
    right_back,
    centre_back,
    left_midfield,
    centre_midfield,
    right_midfield,
    attacker
};
enum class Rating { keeper, defender, sweeper, holding, midfield, attacking, forward, left, right, central };
inline constexpr int natural = 15;

// A versatile player supplies one spot. Defensive and midfield rows
// deliberately number the two non-left slots in a different order.
constexpr Position classify(auto rating) {
    using enum Position;
    const auto plays = [&](Rating field) { return rating(field) >= natural; };
    if (plays(Rating::keeper)) return keeper;
    if (plays(Rating::defender) || plays(Rating::sweeper)) {
        if (plays(Rating::left)) return left_back;
        return plays(Rating::right) ? right_back : centre_back;
    }
    if (plays(Rating::holding) || plays(Rating::midfield) || plays(Rating::attacking)) {
        if (plays(Rating::left)) return left_midfield;
        return plays(Rating::right) ? right_midfield : centre_midfield;
    }
    return plays(Rating::forward) ? attacker : none;
}

inline constexpr unsigned squad_places = 50;
enum class Link { ordinary, assigned, foreign };

// Only temporary records participate. A single stale assignment
// invalidates a previous match, even in the last squad slot.
constexpr bool assigned_squad(auto next) {
    bool found = false;
    for (unsigned i = 0; i < squad_places; ++i) {
        const auto player = next(i, found);
        if (player == Link::foreign) return false;
        found |= player == Link::assigned;
    }
    return found;
}
} // namespace cm::engine::virtual_staff

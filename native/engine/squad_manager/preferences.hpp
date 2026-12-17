#pragma once
#include "numbers.hpp"
#include <cstdint>

namespace cm::engine::squad_manager {
enum class Rating { keeper, defender, sweeper, right, left, midfield, holding, attacking, forward };
// Indices are zero based. A blank profile leaves the existing list alone.
struct Preferences {
    unsigned first, count;
    constexpr bool operator==(const Preferences&) const = default;
};
constexpr int natural = 15;
constexpr Preferences preferences(auto rating) {
    using enum Rating;
    const auto plays = [&](Rating field) { return rating(field) >= natural; };
    if (plays(keeper)) return {0, 1};
    if (plays(defender) || plays(sweeper)) {
        if (plays(right)) return {1, 1};
        if (plays(left)) return {2, 1};
        return {3, 3};
    }
    if (plays(midfield) || plays(holding) || plays(attacking)) return {5, 3};
    if (plays(forward)) return {7, 4};
    return {0, 0};
}
inline constexpr int preference_slots = 5, starters = 11;
constexpr int signed_number(std::uint32_t index, bool managed) {
    const auto value = index + 1;
    return std::int32_t(managed ? value : 0u - value);
}
// The second pass rechecks the actual contract. A write can leave a
// number unassigned even after the local availability map changed.
constexpr void assign_missing(auto& team) {
    team.prepare_choices(preferences([&](Rating field) { return team.rating(field); }));
    if (team.try_preferred()) return;
    team.try_later(starters, maximum_number);
    if (!team.assigned()) team.try_earlier(starters - 1);
}
} // namespace cm::engine::squad_manager

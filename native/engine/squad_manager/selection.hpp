#pragma once
#include "season.hpp"
#include "team.hpp"

namespace cm::engine::squad_manager {
inline constexpr auto registration_positions = formation<1, 4, 0x40, 0x40, 0x10, 4>();
inline constexpr int full_squad = int(registration_positions.size()), replacements = 2, minimum_retained = 21;
inline constexpr int confirmed = 2, provisional = 1, removed = 4, unavailable = 8, excluded = 16;

constexpr int extra_places(std::int8_t phase, bool preview) {
    return new_registration(phase) && !preview ? secondary_places : full_squad - starters;
}
constexpr bool restricted_contract(std::uint8_t flags) {
    return (flags >> 2) == 5;
}
constexpr int carry_forward(std::int8_t previous) {
    if (previous == provisional) return 0;
    if (previous == removed) return confirmed;
    return previous;
}
constexpr int selected_status(bool preview) {
    return preview ? provisional : confirmed;
}
constexpr int omitted_status(bool preview) {
    return preview ? removed : 0;
}
constexpr int after_omission(std::int8_t remaining) {
    return std::max(minimum_retained, int(remaining));
}

// A contract lookup can write the current-contract slot even on
// failure. Check that contract before asking about the secondary one.
constexpr void consider_candidate(auto& candidate) {
    if (!candidate.permanent() || candidate.restricted() || candidate.has_second_contract()) return;
    if (candidate.blocked(unavailable) || candidate.blocked(excluded)) return;
    candidate.include();
    if (!candidate.has_status() || candidate.opening()) return;
    candidate.update_previous();
}
constexpr void select_players(auto& squad) {
    squad.collect();
    squad.filter();
    squad.pick();
    if (squad.revision()) squad.review_omissions();
    squad.mark_selections();
}
} // namespace cm::engine::squad_manager

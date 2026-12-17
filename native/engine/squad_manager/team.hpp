#pragma once
#include "preferences.hpp"
#include <array>
#include <cstdint>

namespace cm::engine::squad_manager {
// Both selection passes share eleven starters and eight reserve roles.
// The final place differs even when each picker is asked for twenty players.
inline constexpr int selection_mask = 0x5840;
template <std::uint16_t... Last> consteval auto formation() {
    return std::to_array<std::uint16_t>({1,    0x804, 0x84, 0x210, 0x204, 0x204, 0x810, 0x210, 0x240, 0x240,
                                         0x90, 0x10,  1,    4,     0x40,  0x40,  0x10,  4,     0x40,  Last...});
}
inline constexpr auto positions = formation<4>();
inline constexpr int secondary_places = int(positions.size()) - starters;
inline constexpr int last_unrestricted = 20, individual_limit = 40;

constexpr bool eligible_role(unsigned role) {
    return role != 6 && role != 7;
}
enum class Decision { keep, duplicate, remove_starter_number, remove_reserve_number, make_negative };
constexpr Decision existing(int index, int magnitude, bool occupied, bool preserve) {
    if (occupied) return Decision::duplicate;
    if (preserve) return Decision::make_negative;
    if (magnitude <= starters && index >= starters) return Decision::remove_starter_number;
    if (magnitude > starters && index < starters) return Decision::remove_reserve_number;
    return Decision::keep;
}

// A cleared number stays empty through this pass. A player
// who entered without a number may take their ordered place.
constexpr void assign_in_order(auto& team) {
    if (!team.present()) return;
    if (team.needs_contract() && !team.eligible()) {
        team.clear_ineligible();
        return;
    }
    if (!team.numbered()) {
        team.take_place_if_free();
        return;
    }
    team.apply(team.decide());
    team.retain_if_numbered();
}

constexpr void assign_team(auto& team) {
    team.collect_players();
    team.select_lineup();
    team.include_remaining();
    team.order_reserves();
    team.close_gaps();
    team.for_each_place();
    team.fill_missing();
    team.publish();
}
} // namespace cm::engine::squad_manager

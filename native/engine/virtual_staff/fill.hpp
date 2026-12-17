#pragma once
#include "assessment.hpp"
#include "pool.hpp"
#include "targets.hpp"

namespace cm::engine::virtual_staff {

constexpr std::uint32_t player_seed(std::uint32_t id, std::uint32_t role, std::uint32_t sequence) {
    return (id + 1) * (role + 1000) * (sequence + 10000);
}

// The alternate national quota can terminate the entire pass,
// including the case where it has just created a player.
constexpr bool fill_nation(auto& team) {
    if (team.primary_shortage()) {
        team.create_primary();
    } else if (has_secondary_place(team)) {
        team.create_secondary();
        if (team.secondary_limit()) return false;
    }
    return true;
}

constexpr void fill_club(auto& team) {
    if (prefer_regular(team) || team.below_limit())
        team.create_regular();
    else if (team.special())
        team.create_special();
    else if (team.can_use_fallback())
        team.create_fallback();
}

// Fill at most one vacancy per position per pass. A shortage consumes
// a place and a pair of IDs even if neither quota creates a player.
constexpr void fill_positions(auto& team) {
    while (team.can_add()) {
        team.begin_pass();
        while (team.can_visit()) {
            if (team.shortage()) {
                team.seed_position();
                if (team.is_nation()) {
                    if (!fill_nation(team)) return;
                } else
                    fill_club(team);
                team.advance();
            }
            team.next_position();
        }
        if (!team.made_progress()) break;
    }
}

// The eligibility check consumes a draw even for an excluded club.
// The human-manager exits after assessment retain the table and do
// not reseed the pool. Only normal completion does both.
constexpr void fill_squad(auto& team) {
    if (!team.eligible()) return;
    if (!team.assess()) {
        team.release_unused();
        return;
    }
    team.choose_targets();
    if (!set_quotas(team)) return;
    team.begin();
    fill_positions(team);
    team.finish();
}
} // namespace cm::engine::virtual_staff

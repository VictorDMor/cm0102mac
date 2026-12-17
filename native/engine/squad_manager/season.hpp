#pragma once
#include "numbers.hpp"
#include <algorithm>

namespace cm::engine::squad_manager {
constexpr bool seed_from_profile(std::uint16_t year) {
    return year == 1998;
}
constexpr int profile_number(std::int8_t recorded) {
    return std::clamp(int(recorded), 0, maximum_number);
}
constexpr int registered_competitions = 3;
constexpr bool new_registration(std::int8_t phase) {
    return phase == 1;
}

// The club notification path confirms provisional numbers. Other clubs
// are reseeded on request before the whole team is numbered together.
constexpr void prepare_club(auto& club) {
    if (club.skip_related()) return;
    club.collect();
    if (club.accepts_news() && !club.automatic()) {
        club.confirm_provisional();
        club.request_numbers();
        return;
    }
    if (club.seed_requested()) club.apply_profiles();
    club.assign_numbers();
}

constexpr void prepare_competitions(auto& calendar) {
    calendar.reset_year();
    while (calendar.more()) {
        if (calendar.present() && calendar.active() && calendar.uses_numbers()) calendar.begin();
        calendar.advance();
    }
}
constexpr void register_teams(auto& tournament) {
    tournament.list_teams();
    while (tournament.more()) {
        if (tournament.participating()) {
            if (tournament.accepts_news())
                tournament.request_squad();
            else
                tournament.pick_squad();
        }
        tournament.advance();
    }
    tournament.release();
}
} // namespace cm::engine::squad_manager

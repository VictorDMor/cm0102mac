// Victor's defaults for a new game (2026-12-05): England, once selected, always plays down to its Conference, and the
// league selection screen no longer offers the "Conference Division" toggle for it (database_seasons.hpp).
//
// The original keeps a nation's choices in its byte at +0x120: 2 playable, 1 background, 4 its optional lower
// divisions (0x10192d60 says whether a nation has any; for England they are the Conference). The league selection
// builder 0x10335500 draws the third toggle only where 0x10192d60 answers yes; the answer is turned to no for England
// at the four places the builder reads it, so the row shows two toggles. The fresh world's setup 0x10343630, which
// every New Game reaches before the countries' constructors (0x1034dea0 -> 0x10191e20), sets England's 4 whenever
// England is selected.
//
// Like the corrected rules, the game runs them and everything that reproduces the original does not: replays and
// checkers never call initialize_new_game_defaults, and the app keeps them off in a session that reproduces the
// original. CM_NEW_GAME_DEFAULTS=1/on or 0/off overrides.
#include "database_seasons.hpp"
#include "guest_abi.hpp"
#include "rule_fixes.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace cm::aot {
namespace {
std::optional<bool> override_from_environment() {
    const char* value = std::getenv("CM_NEW_GAME_DEFAULTS");
    if (!value) return std::nullopt;
    const std::string_view word(value);
    if (word == "1" || word == "on") return true;
    if (word == "0" || word == "off") return false;
    return std::nullopt;
}
std::atomic<bool> enabled{override_from_environment().value_or(false)};
constexpr std::uint8_t playable = 2, background = 1, lower_divisions = 4;
// England's nation: row 14 of the league selection's country descriptors (TOC -0x7b44, 0x4c bytes each).
std::uint32_t england(guest::Cpu& c) { return c.u32(c.toc(-0x7b44) + 14 * 0x4c); }
}

bool new_game_defaults_enabled() { return enabled.load(std::memory_order_relaxed); }
void initialize_new_game_defaults() {
    const bool on = override_from_environment().value_or(!session_reproduces_original());
    enabled.store(on);
    std::fprintf(stderr, "New game defaults: %s\n", on ? "on (England plays its Conference)" : "off (the original's choices)");
}
void new_game_english_conference(State& s) {
    if (!new_game_defaults_enabled()) return;
    guest::Cpu c(s);
    const auto nation = england(c);
    if (!nation) return;
    const auto flags = c.u8(nation + 0x120);
    if (flags & (playable | background)) c.put8(nation + 0x120, std::uint8_t(flags | lower_divisions));
}
void new_game_hide_conference_toggle(State& s) {
    if (!new_game_defaults_enabled()) return;
    guest::Cpu c(s);
    // After `bl 0x10192d60` with the row's nation in r17; the builder tests r3's low byte next.
    if ((c.r(3) & 0xff) && c.r(17) == england(c)) c.set(3, 0);
}
}

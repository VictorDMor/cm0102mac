#include "rule_fixes.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>

extern char** environ;

namespace cm::aot {
namespace {
// CM_RULE_FIXES: "1" or "on" turns the fixes on, "0" or "off" off; anything else is no override.
std::optional<bool> override_from_environment() {
    const char* value = std::getenv("CM_RULE_FIXES");
    if (!value) return std::nullopt;
    const std::string_view word(value);
    if (word == "1" || word == "on") return true;
    if (word == "0" || word == "off") return false;
    return std::nullopt;
}
bool reproducing_original() {
    if (std::getenv("CM_AOT_LAUNCH_CAPTURE") || std::getenv("CM_AOT_SEASON_REFERENCE")) return true;
    if (const char* order = std::getenv("CM_MATCH_DAY_ORDER"); order && std::string_view(order) == "original") return true;
    for (char** entry = environ; entry && *entry; ++entry) {
        const std::string_view text(*entry);
        const auto name = text.substr(0, text.find('='));
        if (name.starts_with("CM_") && name.ends_with("_ORIGINAL")) return true;
    }
    return false;
}
// Set once at the app's start, before the game runs. The override
// also applies where initialize_rule_fixes never runs (replays, checkers), so a comparison can run either way.
std::atomic<bool> enabled{override_from_environment().value_or(false)};
}
bool session_reproduces_original() { return reproducing_original(); }
bool rule_fixes_enabled() { return enabled.load(std::memory_order_relaxed); }
void initialize_rule_fixes() {
    const bool on = override_from_environment().value_or(!reproducing_original());
    enabled.store(on);
    std::fprintf(stderr, "Rule fixes: %s\n",
                 on ? "on (captain selection, peak age, stats-less competition, slot offer, club hiring, "
                      "board reviews, attendance travel in km and reviewed city positions, away manager points, "
                      "cup podium bonuses, team selection, Golden Boot, Polish, Russian and German monthly awards, "
                      "discipline fines)"
                    : "off (the original's rules)");
}
}

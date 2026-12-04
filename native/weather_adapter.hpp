#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine listed in weather_routines.inc (WEATHER.CPP's match-day weather,
// tools/weather_audit.py): runs it as C++ (weather.hpp) and continues at the return address. Drafts (WEATHER_DRAFT) keep their generated body
// in production; false also while a checker runs the original body (routine_check.hpp), for routines a check run leaves out
// (--only), or with CM_WEATHER_ORIGINAL=1.
bool try_modern_weather(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine reached through the dispatcher.
bool weather_dispatch_probe(State& s);
bool weather_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool weather_code(std::uint32_t address);
// The end of a listed routine's body, 0 for an address that is no listed entry.
std::uint32_t weather_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned weather_results(std::uint32_t entry);
// Listed as WEATHER_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> weather_production_entries();
// Every routine weather_routines.inc lists (drafts too).
std::vector<std::uint32_t> weather_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or its C++ from its entry state to its return.
void weather_run_original(State& s, std::uint32_t entry);
void weather_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool weather_declining;
}

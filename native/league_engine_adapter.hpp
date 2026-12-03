#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine of the original's Italian series ITA_SER_A/B/C1A/C1B/C2A/C2B/C2C.CPP
// (tools/league_engine_audit.py): runs it as C++ (the league engine, league_engine.hpp) and continues at the
// return address. Drafts (LEAGUE_ENGINE_DRAFT) keep their generated body in production; false also while a
// checker runs the original body (routine_check.hpp), for routines a check run leaves out (--only), or with
// CM_LEAGUE_ENGINE_ORIGINAL=1.
bool try_modern_league_engine(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine reached through the dispatcher.
bool league_engine_dispatch_probe(State& s);
bool league_engine_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool league_engine_code(std::uint32_t address);
// The end of a listed routine's body, 0 for an address that is no listed entry.
std::uint32_t league_engine_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned league_engine_results(std::uint32_t entry);
// Listed as LEAGUE_ENGINE_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> league_engine_production_entries();
// Every routine league_engine_routines.inc lists (drafts too).
std::vector<std::uint32_t> league_engine_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or its C++ from its entry state to its return.
void league_engine_run_original(State& s, std::uint32_t entry);
void league_engine_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool league_engine_declining;
}

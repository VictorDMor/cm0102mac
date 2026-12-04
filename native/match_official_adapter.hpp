#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine listed in match_official_routines.inc (MATCH_OFFICIAL.CPP's referee object,
// tools/match_official_audit.py): runs it as C++ (match_official.hpp) and continues at the return address. Drafts (MATCH_OFFICIAL_DRAFT) keep their generated body
// in production; false also while a checker runs the original body (routine_check.hpp), for routines a check run leaves out
// (--only), or with CM_MATCH_OFFICIAL_ORIGINAL=1.
bool try_modern_match_official(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine reached through the dispatcher.
bool match_official_dispatch_probe(State& s);
bool match_official_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool match_official_code(std::uint32_t address);
// The end of a listed routine's body, 0 for an address that is no listed entry.
std::uint32_t match_official_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned match_official_results(std::uint32_t entry);
// Listed as MATCH_OFFICIAL_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> match_official_production_entries();
// Every routine match_official_routines.inc lists (drafts too).
std::vector<std::uint32_t> match_official_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or its C++ from its entry state to its return.
void match_official_run_original(State& s, std::uint32_t entry);
void match_official_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool match_official_declining;
}

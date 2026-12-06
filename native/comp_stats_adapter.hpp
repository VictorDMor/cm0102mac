#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine listed in comp_stats_routines.inc (COMP_STATS.CPP,
// tools/comp_stats_audit.py): runs it as C++ (comp_stats.hpp) and continues at the return address. Drafts (COMP_STATS_DRAFT) keep their generated body
// in production; false also while a checker runs the original body (routine_check.hpp), for routines a check run leaves out
// (--only), or with CM_COMP_STATS_ORIGINAL=1.
bool try_modern_comp_stats(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine reached through the dispatcher.
bool comp_stats_dispatch_probe(State& s);
bool comp_stats_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool comp_stats_code(std::uint32_t address);
// The end of a listed routine's body, 0 for an address that is no listed entry.
std::uint32_t comp_stats_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned comp_stats_results(std::uint32_t entry);
// Listed as COMP_STATS_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> comp_stats_production_entries();
// Every routine comp_stats_routines.inc lists (drafts too).
std::vector<std::uint32_t> comp_stats_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or its C++ from its entry state to its return.
void comp_stats_run_original(State& s, std::uint32_t entry);
void comp_stats_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool comp_stats_declining;
// Whether the entry runs as C++ in this process now (listed as COMP_STATS_ROUTINE, no original switch, no checker):
// the heapsort's native stretch answers the comparators only then (qsort4x.cpp).
bool comp_stats_owns(std::uint32_t entry);
}

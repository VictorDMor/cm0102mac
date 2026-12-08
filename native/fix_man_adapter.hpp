#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine listed in fix_man_routines.inc (FIX_MAN.CPP, the fixture manager,
// tools/fix_man_audit.py): runs it as C++ (fix_man.hpp) and continues at the return address. Drafts (FIX_MAN_DRAFT) keep their generated body
// in production; false also while a checker runs the original body (routine_check.hpp), for routines a check run leaves out
// (--only), or with CM_FIX_MAN_ORIGINAL=1.
bool try_modern_fix_man(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine reached through the dispatcher.
bool fix_man_dispatch_probe(State& s);
bool fix_man_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool fix_man_code(std::uint32_t address);
// The end of a listed routine's body, 0 for an address that is no listed entry.
std::uint32_t fix_man_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned fix_man_results(std::uint32_t entry);
// Listed as FIX_MAN_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> fix_man_production_entries();
// Every routine fix_man_routines.inc lists (drafts too).
std::vector<std::uint32_t> fix_man_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or its C++ from its entry state to its return.
void fix_man_run_original(State& s, std::uint32_t entry);
void fix_man_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool fix_man_declining;
// Whether the entry runs as C++ in this process now (listed as FIX_MAN_ROUTINE, no original switch, no checker, no dispatch
// probe, which must see every call): a C++ caller may then call the typed function directly (fix_man::call in fix_man.hpp).
bool fix_man_owns(std::uint32_t entry);
}

#pragma once
#include "aot_runtime.hpp"

namespace cm::aot {
// Hook at the entry of each routine in match_pl_routines.inc (the
// original's MATCH_PL.CPP): runs it as C++ and continues at the return
// address. Always true, except while a checker runs the original body
// (routine_check.hpp), for routines a check run leaves out (--only), or with
// CM_MATCH_PL_ORIGINAL=1.
bool try_modern_match_pl(State& s, std::uint32_t entry);
// Shared by the dedicated movement hook so module-wide original/only controls
// also cover that entry while retaining its per-state diagnostic routes.
bool match_pl_route_allowed(std::uint32_t entry);
// CM_MATCH_PL_ORIGINAL: every MATCH_PL routine runs its original body.
bool match_pl_original_mode();
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine
// reached through the dispatcher, hooked by the generator or not yet.
bool match_pl_dispatch_probe(State& s);
bool match_pl_lists(std::uint32_t entry);
// Written native-first: checked under routine_check_native_contract (synthetic checkers too).
bool match_pl_native_first(std::uint32_t entry);
// The results a listed routine declares (match_pl_routines.inc): what its callers read.
unsigned match_pl_result_flags(std::uint32_t entry);
// For synthetic calls (routine_check.hpp): run one routine's original body or
// its C++ from its entry state to its return.
void match_pl_run_original(State& s, std::uint32_t entry);
void match_pl_run_rewrite(State& s, std::uint32_t entry);
}

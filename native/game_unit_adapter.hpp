#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine of the original's GAME.CPP
// (tools/game_unit_audit.py): runs it as C++ and continues at the return
// address. Drafts (GAME_UNIT_DRAFT) keep their generated body in production;
// false also while a checker runs the original body (routine_check.hpp), for
// routines a check run leaves out (--only), or with CM_GAME_UNIT_ORIGINAL=1.
bool try_modern_game_unit(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine
// reached through the dispatcher.
bool game_unit_dispatch_probe(State& s);
bool game_unit_lists(std::uint32_t entry);
// Whether the address lies in the body of a listed routine (a call site's return address).
bool game_unit_code(std::uint32_t address);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned game_unit_results(std::uint32_t entry);
// Listed as GAME_UNIT_ROUTINE: the hook runs it in production.
std::vector<std::uint32_t> game_unit_production_entries();
// Every routine game_unit_routines.inc lists (drafts too).
std::vector<std::uint32_t> game_unit_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or
// its C++ from its entry state to its return.
void game_unit_run_original(State& s, std::uint32_t entry);
void game_unit_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool game_unit_declining;
// The splice points of 0x1011c330 (game_unit_daily_sections.inc; tools/game_unit_audit.py GAME_UNIT_SPLICES): each carries
// `if (game_unit_splicing) [[unlikely]] if (game_unit_splice(s, pc)) return true;` before its step. The flag is set only
// while the draft's C++ driver (game_unit_daily.cpp) runs a stretch of the generated body; the app and every original run
// leave it false, so production pays one predictable branch.
extern bool game_unit_splicing;
bool game_unit_splice(State& s, std::uint32_t pc);
}

#pragma once
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <vector>

namespace cm::aot {
// Hook at the entry of each routine of the original's MANAGER_MANAGER.CPP
// (tools/manager_manager_audit.py): runs it as C++ and continues at the return
// address. Drafts (MANAGER_MANAGER_DRAFT) keep their generated body in production;
// false also while a checker runs the original body (routine_check.hpp), for
// routines a check run leaves out (--only), or with CM_MANAGER_MANAGER_ORIGINAL=1.
bool try_modern_manager_manager(State& s, std::uint32_t entry);
// For check tools (routine_check.hpp dispatch_probe): runs a listed routine
// reached through the dispatcher, hooked by the generator or not yet.
bool manager_manager_dispatch_probe(State& s);
bool manager_manager_lists(std::uint32_t entry);
// Whether the entry is written native-first and compared under the native contract
// (manager_manager_native.inc; routine_check.hpp).
bool manager_manager_native(std::uint32_t entry);
// Whether the checker leaves the entry's dead stack out (every entry but the ones the stack audit lists as
// leaving bytes for a later reader).
bool manager_manager_dead_stack_free(std::uint32_t entry);
// How far below the entry stack pointer a leave-reader's dead stack stays compared.
std::uint32_t manager_manager_dead_stack_depth(std::uint32_t entry);
// Which of r4-r10 (bit n for rN) the checker compares at the entry's return under the full-image contract: the ones
// its callers read after the call (manager_manager_after_reads.inc).
std::uint32_t manager_manager_volatile_mask(std::uint32_t entry);
// Whether the address lies in the body of a routine written native-first (a call site's return address).
bool manager_manager_native_code(std::uint32_t address);
// The end of a listed routine (its entry when not listed): for the checker.
std::uint32_t manager_manager_routine_end(std::uint32_t entry);
// The result registers the entry's line declares (RoutineChecker::result_r3 / result_f1).
unsigned manager_manager_results(std::uint32_t entry);
// Listed as MANAGER_MANAGER_ROUTINE: the generator hooks its entry in production.
std::vector<std::uint32_t> manager_manager_production_entries();
// Every routine manager_manager_routines.inc lists (drafts too).
std::vector<std::uint32_t> manager_manager_entries();
// For synthetic calls (routine_check.hpp): run one routine's original body or
// its C++ from its entry state to its return.
void manager_manager_run_original(State& s, std::uint32_t entry);
void manager_manager_run_rewrite(State& s, std::uint32_t entry);
// Set while every routine runs its original body.
extern bool manager_manager_declining;
// Checker only (null in the app): told of each call of a listed routine before
// it runs, from the entry state.
extern void (*manager_manager_call_observer)(State&, std::uint32_t entry, unsigned results);
// Check tools only (null in the app): called as 0x101aaa90 starts, on the original side (at its generated entry) and
// the rewrite side alike, with the entry stack pointer still in r1. The checker writes the frame's offer record
// (sp-0x90..sp-0x68) there: bytes the routine copies to the heap without writing on some paths, which hold what
// earlier callees left, and which native-first callees leave otherwise (docs/cpp-rewrites.md, B15).
extern void (*manager_manager_record_probe)(State&);
namespace manager_manager {
// A call from one rewritten MANAGER_MANAGER.CPP routine to another (or to any
// routine): runs a listed routine's C++ in place, at the original return
// address `back`; a checker's parent goes through the hook, so nested calls
// are checked too, and routines a check run leaves out run their originals.
void call(guest::Cpu& c, std::uint32_t entry, std::uint32_t back);
}
}

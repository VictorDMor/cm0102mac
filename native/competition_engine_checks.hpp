#pragma once
// The competition engines' checker harness (native/competition_engine_checks.cpp): the forked original/C++ comparison
// of a family of routines from a real state (a career with --world), the same call with mutated inputs (values the
// original actually read), the call trace and its comparison, accepted findings, the production proof and
// --verify-rewrite. A family (the league engine, the cup engine) describes itself with a `Family` and its `main` is
//
//     int main(int argc, char** argv) { return cm::aot::competition_engine_checks::run_checks(argc, argv, family); }
//
// A family registers its case lists in `family.registry` (a CaseRegistry): the league engine's LEAGUE_ENGINE_CASES
// macro (league_engine_checks.hpp) is one such registration; a new family builds its own macro the same way (a static
// object whose constructor appends {name, list} to its registry, the list taking the State and appending Cases).
// Pointers and states come from the real game, never fabricated.
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <cstdio>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::competition_engine_checks {
// A mapped area outside the game's memory for rows a case builds (stage rows, a scratch file's buffers, handles).
inline constexpr std::uint32_t scratch_base = 0x60000000, scratch_size = 0x400000;
struct Write { unsigned size; std::uint32_t address, value; };
struct Case {
    std::uint32_t entry = 0;
    std::vector<std::pair<unsigned, std::uint32_t>> registers;  // r3...
    std::vector<Write> memory;                                  // applied to both sides, undone afterwards
    std::optional<double> f1;
    std::string label = {};
    // Another module's routines answered on both sides (entry, r3) when dispatched, with no
    // body run: for paths that depend on what the snapshot can't produce. An entry listed several times
    // answers its successive calls in the order listed (the last repeats).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {};
    // Memory written on both sides each time a routine the checked one calls is dispatched, before
    // it runs (or is answered): for outcomes that need a record to change in the middle of a call,
    // which no starting state produces. The comparison is of the two bodies from that same event.
    // The routine must reach the dispatcher on both sides (not a routine under check, a leaf run in
    // place or a tactics owner); with --call-trace a poke that fires on one side more than on the
    // other is a finding, and the ones that fire on neither are counted (pokes_unfired).
    struct Poke { std::uint32_t entry; std::vector<Write> writes; };
    std::vector<Poke> pokes = {};
    // The run ends as the game's exit would (ApplicationExit, what the original does at 0x1076f7d0) when `entry` is dispatched for the nth time (1-based), on
    // both sides: for a loop the original never leaves (the game driver). The case's expectation (`verify`) runs on the state at that moment, and the comparison
    // is of the memory written up to it (and the imports seen), not of the registers.
    std::vector<std::pair<std::uint32_t, unsigned>> exits = {};
    // An expectation checked on the final state of both runs (not of the mutated ones): false is a failure of the whole check. For what
    // the two runs can agree on and still get wrong (the bytes of a file against an independent serialization, a round trip).
    std::function<bool(State&)> verify = nullptr;
    // Start with FPSCR cleared (the snapshot's has the sticky inexact bit set, which hides a missing inexact result).
    bool clear_fpscr = false;
    // When nonzero, each answered call of the pointer-call glue 0x10781320 writes r12 (the descriptor the caller loaded from the object's vtable) at glue_log + 4 * the
    // call's ordinal, on both sides: the answer carries no r12 otherwise, so a call through the wrong vtable slot would be invisible.
    std::uint32_t glue_log = 0;
    // Set by the runner: the case's place among its routine's cases as built (before a label filter or a shard).
    unsigned ordinal = 0;
    // Entries of this unit the case answers although the checker checks them: allowed only for a routine both sides reach through
    // the dispatcher (the game driver's cases answer 0x1011c330, which the C++ driver calls with c.call and the original's page in
    // place, declining to the dispatcher): the answer then applies to both sides alike.
    std::vector<std::uint32_t> answered_checked = {};
    // An answer for one call only: the `nth` dispatch (from 1) of `entry` in a run is answered with `answer` and the others run. For a
    // failure at a later call of the same routine (the second allocation of a constructor). Like `answers`, it reaches only calls both
    // sides make through the dispatcher.
    struct NthAnswer { std::uint32_t entry; unsigned nth; std::uint32_t answer; };
    std::vector<NthAnswer> nth_answers = {};
    // Runs in each compared child (and in the child that finds the reads to mutate) before the routine under test, on both sides alike: brings the
    // world to a state the career does not hold by running original routines (original_call below): the season's set-up, a stage advanced. It restores
    // the registers it was given; its memory effects stay. Sees the case's `memory` writes.
    std::function<void(State&)> setup = nullptr;
    // A service for the imports of a file or archive layer the checker's host lacks: called first for each dispatch of any routine a run makes
    // (before the exit, the pokes and the answers), on both sides alike, in the process that runs the side. It returns true when it served the
    // call, having set what the callee returns (r3, its memory effects) and pc to the link register. It may keep what it sees (the bytes a
    // routine writes, the arguments it passes) in host state the case's `verify` reads, since that runs in the same process after the routine.
    // Not called for a routine under check.
    std::function<bool(State&)> service = nullptr;
    // The same for the native OS bridge's imports by name ("CarbonLib::FSMakeFSSpec"): a generated original reaches an import through its glue
    // without a dispatch, so only its name shows. Called with the state at the import (arguments in r3...) and returns true when it served the
    // call (set r3, then pc to the link register).
    std::function<bool(State&, const std::string&)> import_service = nullptr;
};
// Writes for a case's memory, and a label's hex.
inline Write w8(std::uint32_t at, std::uint32_t value) { return {1, at, value & 0xff}; }
inline Write w16(std::uint32_t at, std::uint32_t value) { return {2, at, value & 0xffff}; }
inline Write w32(std::uint32_t at, std::uint32_t value) { return {4, at, value}; }
inline void append(std::vector<Write>& to, const std::vector<Write>& more) { to.insert(to.end(), more.begin(), more.end()); }
inline std::string hex(std::uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "%x", value);
    return text;
}

// A case list: appends the family's Cases (the family's own scenario view of the State is built inside).
using CaseListFn = std::function<void(State&, std::vector<Case>&)>;
struct CaseRegistry {
    std::vector<std::pair<const char*, CaseListFn>> blocks;
};
// Argument findings accepted with evidence for native-first entries; `back` is the address of the `bl`.
struct AcceptedFinding { std::uint32_t back, target; unsigned reg; const char* reason; };
// An entry whose callers read only some of r4-r10 after the call: bit n of `mask` is r(4+n).
struct VolatileRead { std::uint32_t entry; unsigned mask; };
// What the harness needs of a family of routines. The pointers are the family's adapter (the league engine's
// league_engine_adapter.hpp is the model): the listed routines, their original and C++ bodies, and the probes.
struct Family {
    const char* binary;       // "cm-league-engine-checks": the usage line
    const char* description;  // "Italian series": "the <description> routine differs from the original"
    const char* env_prefix;   // "CM_LEAGUE_ENGINE": <prefix>_BLOCK, _LABEL, _CASE, _REPORT, _FIRST_ASSERT, _ANSWER_JUNK
    const char* routines_file;  // "league_engine_routines.inc": named when nothing is listed
    // The family's code spans (family_code), the number of routines of the whole family (--require-all), and the
    // trace's notion of "the module's own code".
    bool (*family_code)(std::uint32_t);
    std::size_t routine_count;
    // The entry list and what the adapter knows of an entry: listed, the body of a listed routine (a call site's
    // return address), the end of its body (0 for no listed entry), the result registers its line declares
    // (RoutineChecker::result_*), every listed entry, and the ones listed for production.
    bool (*lists)(std::uint32_t);
    bool (*code)(std::uint32_t);
    std::uint32_t (*end_of)(std::uint32_t);
    unsigned (*results)(std::uint32_t);
    std::vector<std::uint32_t> (*entries)();
    std::vector<std::uint32_t> (*production_entries)();
    // One routine's original body or its C++ from its entry state to its return, and whether every routine declines to
    // its original body (the production proof's control).
    void (*run_original)(State&, std::uint32_t);
    void (*run_rewrite)(State&, std::uint32_t);
    void (*set_declining)(bool);
    // Entries whose r4-r10 at return no caller reads (the listing's proof), and those read only in part.
    std::span<const std::uint32_t> volatile_free;
    std::span<const VolatileRead> volatile_read;
    std::span<const AcceptedFinding> accepted;
    // {return address after the original's `bl`, callee}: other units' C++ the rewrites call typed, not traced.
    std::span<const std::pair<std::uint32_t, std::uint32_t>> typed_sites;
    CaseRegistry* registry;
    // Builds what the case lists need that the career lacks (the league engine's missing series), before the cases.
    void (*prepare_world)(State&);
    // Prints the case counts of the unfiltered lists (its "cases by ..." lines and "entries with no case").
    void (*print_case_counts)(const std::vector<Case>&);
    bool native_first = true;       // compared under the native contract (r4-r10 are not compared)
    bool dead_stack_free = true;
};
// The harness: parses the options (--world, --all, --every, --mutate, --mutated-calls, --seed, --only, --corrupt,
// --no-cases, --strict, --require-all, --show-faults, --call-trace, --show-sites, --corrupt-trace,
// --argument-masks, --null-page, --production, --verify-rewrite), runs the cases and prints the summary.
int run_checks(int argc, char** argv, const Family& family);
}

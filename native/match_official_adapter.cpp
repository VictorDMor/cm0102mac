#include "match_official_adapter.hpp"
#include "match_official.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <stdexcept>

namespace cm::aot {
// Set while a checker child runs original bodies, and for the whole run with CM_MATCH_OFFICIAL_ORIGINAL=1 (to compare a build's
// behaviour without the rewrites).
bool match_official_declining = std::getenv("CM_MATCH_OFFICIAL_ORIGINAL") != nullptr;
namespace {
using guest::Cpu;
[[maybe_unused]] constexpr unsigned NONE = 0, R3 = RoutineChecker::result_r3, R4 = RoutineChecker::result_r4, F1 = RoutineChecker::result_f1;
struct Routine {
    std::uint32_t entry = 0, end = 0;
    unsigned results = 0;
    void (*hook)(Cpu&) = nullptr;
    bool production = false;  // MATCH_OFFICIAL_ROUTINE; a MATCH_OFFICIAL_DRAFT runs in check tools only
};
#define MATCH_OFFICIAL_ROUTINE(entry, end, results, digest, ...) Routine{entry, end, results, __VA_ARGS__, true},
#define MATCH_OFFICIAL_DRAFT(entry, end, results, digest, ...) Routine{entry, end, results, __VA_ARGS__, false},
// The list ends with a sentinel: match_official_routines.inc may list nothing.
constexpr Routine listed_routines[] = {
#include "match_official_routines.inc"
    Routine{},
};
#undef MATCH_OFFICIAL_DRAFT
#undef MATCH_OFFICIAL_ROUTINE
constexpr std::size_t routine_count = std::size(listed_routines) - 1;
constexpr auto sorted_routines() {
    std::array<Routine, routine_count> table{};
    for (std::size_t n = 0; n < routine_count; ++n) table[n] = listed_routines[n];
    std::ranges::sort(table, {}, &Routine::entry);
    return table;
}
constexpr auto routines = sorted_routines();
static_assert(std::ranges::adjacent_find(routines, {}, &Routine::entry) == routines.end(), "a routine is listed twice");

const Routine* listed(std::uint32_t entry) {
    const auto found = std::ranges::lower_bound(routines, entry, {}, &Routine::entry);
    return found != routines.end() && found->entry == entry ? &*found : nullptr;
}
void run_rewrite(State& s, std::uint32_t entry) {
    Cpu c(s);
    listed(entry)->hook(c);
    c.finish();
}
void run_original(State& s, std::uint32_t entry) { run_original_body(s, entry, match_official_declining); }
// Every routine is native inside (CLAUDE.md's per-reader contract): a check compares the results, the non-volatile registers,
// FPSCR, the heap and memory outside the dead stack (routine_check.hpp).
struct NativeContract {
    bool before = routine_check_native_contract;
    NativeContract() { routine_check_native_contract = true; }
    ~NativeContract() { routine_check_native_contract = before; }
};
bool run(State& s, const Routine& routine) {
    if (routine_checker) [[unlikely]] {
        const NativeContract contract;
        routine_checker->check(s, routine.entry, run_original, run_rewrite, routine.results);
    }
    Cpu c(s);
    routine.hook(c);
    c.finish();
    return true;
}
}

bool match_official_lists(std::uint32_t entry) { return listed(entry) != nullptr; }
bool match_official_code(std::uint32_t address) {
    return std::ranges::any_of(routines, [&](const Routine& r) { return address >= r.entry && address < r.end; });
}
std::uint32_t match_official_end(std::uint32_t entry) {
    const auto* routine = listed(entry);
    return routine ? routine->end : 0;
}
unsigned match_official_results(std::uint32_t entry) {
    const auto* routine = listed(entry);
    return routine ? routine->results : 0;
}
std::vector<std::uint32_t> match_official_production_entries() {
    std::vector<std::uint32_t> entries;
    for (const auto& routine : routines) if (routine.production) entries.push_back(routine.entry);
    return entries;
}
std::vector<std::uint32_t> match_official_entries() {
    std::vector<std::uint32_t> entries;
    for (const auto& routine : routines) entries.push_back(routine.entry);
    return entries;
}

bool match_official_dispatch_probe(State& s) {
    if (match_official_declining) return false;
    const auto* routine = listed(s.pc);
    // As try_modern_match_official: a draft runs only under a checker.
    if (!routine || (!routine_checker && !routine->production)) return false;
    return (!routine_checker || routine_checker->wants(s.pc)) && run(s, *routine);
}

bool try_modern_match_official(State& s, std::uint32_t entry) {
    // A check run with --only runs the other routines' originals, so each routine is checked at every call from the original's
    // own callers.
    if (match_official_declining || (routine_checker && !routine_checker->wants(entry))) return false;
    const auto* routine = listed(entry);
    // A draft outside a checker, or an entry not written yet: the generated body runs.
    if (!routine || (!routine_checker && !routine->production)) return false;
    return run(s, *routine);
}
void match_official_run_original(State& s, std::uint32_t entry) { run_original(s, entry); }
void match_official_run_rewrite(State& s, std::uint32_t entry) { run_rewrite(s, entry); }
}

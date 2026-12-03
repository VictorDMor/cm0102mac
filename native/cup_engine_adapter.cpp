#include "cup_engine_adapter.hpp"
// cup_engine.hpp (the engine's typed roles and the profiles) is what the routine lines call; while no line is listed the adapter needs nothing from it.
#include "cup_engine_detail.hpp"
#define CM_CUP_ENGINE_DECLARED 1
#include "routine_check.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <stdexcept>

namespace cm::aot {
// Set while a checker child runs original bodies, and for the whole run with CM_CUP_ENGINE_ORIGINAL=1 (to compare a build's
// behaviour without the engine).
bool cup_engine_declining = std::getenv("CM_CUP_ENGINE_ORIGINAL") != nullptr;
namespace {
using guest::Cpu;
#if defined(CM_CUP_ENGINE_DECLARED)
using namespace cup_engine;
#endif
// The return address of new_season's call of select_entrants: the caller a failure policy tells apart (Rules::failure).
[[maybe_unused]] std::uint32_t rollover_site(const cup_engine::Profile& p) {
    using cup_engine::Role;
    return competition_engine::site_back(p.binding.sites[std::size_t(Role::new_season)], p.binding.entry(Role::new_season),
                                         p.binding.entry(Role::select_entrants));
}
[[maybe_unused]] constexpr unsigned NONE = 0, R3 = RoutineChecker::result_r3, R4 = RoutineChecker::result_r4, F1 = RoutineChecker::result_f1;
struct Routine {
    std::uint32_t entry = 0, end = 0;
    unsigned results = 0;
    void (*hook)(Cpu&) = nullptr;
    bool production = false;  // CUP_ENGINE_ROUTINE; a CUP_ENGINE_DRAFT runs in check tools only
};
#define CUP_ENGINE_ROUTINE(entry, end, results, digest, ...) Routine{entry, end, results, __VA_ARGS__, true},
#define CUP_ENGINE_DRAFT(entry, end, results, digest, ...) Routine{entry, end, results, __VA_ARGS__, false},
// The list ends with a sentinel: cup_engine_routines.inc may list nothing.
constexpr Routine listed_routines[] = {
#include "cup_engine_routines.inc"
    Routine{},
};
#undef CUP_ENGINE_DRAFT
#undef CUP_ENGINE_ROUTINE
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
void run_original(State& s, std::uint32_t entry) { run_original_body(s, entry, cup_engine_declining); }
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

bool cup_engine_lists(std::uint32_t entry) { return listed(entry) != nullptr; }
bool cup_engine_code(std::uint32_t address) {
    return std::ranges::any_of(routines, [&](const Routine& r) { return address >= r.entry && address < r.end; });
}
std::uint32_t cup_engine_end(std::uint32_t entry) {
    const auto* routine = listed(entry);
    return routine ? routine->end : 0;
}
unsigned cup_engine_results(std::uint32_t entry) {
    const auto* routine = listed(entry);
    return routine ? routine->results : 0;
}
std::vector<std::uint32_t> cup_engine_production_entries() {
    std::vector<std::uint32_t> entries;
    for (const auto& routine : routines) if (routine.production) entries.push_back(routine.entry);
    return entries;
}
std::vector<std::uint32_t> cup_engine_entries() {
    std::vector<std::uint32_t> entries;
    for (const auto& routine : routines) entries.push_back(routine.entry);
    return entries;
}

bool cup_engine_dispatch_probe(State& s) {
    if (cup_engine_declining) return false;
    const auto* routine = listed(s.pc);
    // As try_modern_cup_engine: a draft runs only under a checker.
    if (!routine || (!routine_checker && !routine->production)) return false;
    return (!routine_checker || routine_checker->wants(s.pc)) && run(s, *routine);
}

bool try_modern_cup_engine(State& s, std::uint32_t entry) {
    // A check run with --only runs the other routines' originals, so each routine is checked at every call from the original's
    // own callers.
    if (cup_engine_declining || (routine_checker && !routine_checker->wants(entry))) return false;
    const auto* routine = listed(entry);
    // A draft outside a checker, or an entry not written yet: the generated body runs.
    if (!routine || (!routine_checker && !routine->production)) return false;
    return run(s, *routine);
}
void cup_engine_run_original(State& s, std::uint32_t entry) { run_original(s, entry); }
void cup_engine_run_rewrite(State& s, std::uint32_t entry) { run_rewrite(s, entry); }
}

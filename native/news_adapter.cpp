#include "news_adapter.hpp"
#include "news.hpp"
#include "compat/news/word.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>

#if defined(CM_NEWS_COVERAGE)
extern "C" int __llvm_profile_write_file(void);
#endif

namespace cm::aot {
namespace {
using guest::Cpu;
// Set while a checker child runs original bodies, and for the whole run with
// CM_NEWS_ORIGINAL=1 (to compare a build's behaviour without the rewrites).
bool declining = std::getenv("CM_NEWS_ORIGINAL") != nullptr;
[[maybe_unused]] constexpr unsigned NONE = 0, R3 = RoutineChecker::result_r3, F1 = RoutineChecker::result_f1;
struct Routine {
    std::uint32_t entry;
    unsigned results;
    void (*hook)(Cpu&);
};
#define NEWS_ROUTINE(entry, end, results, digest, ...) Routine{entry, results, __VA_ARGS__},
#define NEWS_DRAFT NEWS_ROUTINE
constexpr auto sorted_routines() {
    auto table = std::to_array<Routine>({
#include "news_routines.inc"
    });
    std::ranges::sort(table, {}, &Routine::entry);
    return table;
}
#undef NEWS_DRAFT
#undef NEWS_ROUTINE
constexpr auto routines = sorted_routines();
static_assert(std::ranges::adjacent_find(routines, {}, &Routine::entry) == routines.end(), "a routine is listed twice");

constexpr const Routine* listed(std::uint32_t entry) {
    const auto found = std::ranges::lower_bound(routines, entry, {}, &Routine::entry);
    return found != routines.end() && found->entry == entry ? &*found : nullptr;
}
void run_rewrite(State& s, std::uint32_t entry) {
    Cpu c(s);
    listed(entry)->hook(c);
    c.finish();
}
void run_original(State& s, std::uint32_t entry) { run_original_body(s, entry, declining); }
bool selected(std::uint32_t entry) {
    return !declining && (!routine_checker || routine_checker->wants(entry));
}
bool run(State& s, const Routine& routine) {
    if (routine_checker) routine_checker->check(s, routine.entry, run_original, run_rewrite, routine.results);
    Cpu c(s);
    routine.hook(c);
    c.finish();
    return true;
}
}

bool news::PayloadWord::enter(State& s, std::uint32_t entry) {
    if (!selected(entry)) return false;
    // Bind both hooks from the registry once, outside the field loop.
    constexpr auto put = listed(writer), get = listed(reader);
    static_assert(put && get);
    if (entry == writer) return run(s, *put);
    if (entry == reader) return run(s, *get);
    return false;
}

bool news_lists(std::uint32_t entry) { return listed(entry) != nullptr; }

bool news_dispatch_probe(State& s) {
    if (declining) return false;
    const auto* routine = listed(s.pc);
    return routine && (!routine_checker || routine_checker->wants(s.pc)) && run(s, *routine);
}

bool try_modern_news(State& s, std::uint32_t entry) {
    // A check run with --only runs the other routines' originals, so each
    // routine is checked at every call from the original's own callers.
    if (!selected(entry)) return false;
    const auto* routine = listed(entry);
    if (!routine) throw std::runtime_error("Unknown NEWS.CPP routine " + hex_address(entry));
    return run(s, *routine);
}
void news_run_original(State& s, std::uint32_t entry) { run_original(s, entry); }
void news_run_rewrite(State& s, std::uint32_t entry) {
#if defined(CM_NEWS_COVERAGE)
    // Routine-check children use _exit; flush counters to the private profile.
    // Forked writes may share a cached filename; LLVM merges appended records.
    struct Flush { ~Flush() { __llvm_profile_write_file(); } } flush;
#endif
    run_rewrite(s, entry);
}
}

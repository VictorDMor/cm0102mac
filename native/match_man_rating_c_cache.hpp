#pragma once
// A per-set-up cache of rating_c (0x10211e70) results (Victor, 2026-12-05: "do what you think is best, I don't mind
// changing the rules"; CLAUDE.md).
// Match set-up rates the same person for the same place again and again while it picks each side: on ref-week 72% of
// the calls inside set_up_match repeat an earlier call of the same set-up with the same inputs, always with the same
// result. Within one set-up a repeat returns the stored result without running the rating.
//
// The key is everything the rating reads that is not game memory: its eight register arguments and the caller's seven
// stack words (sp+0x38..0x50 on entry). The caller registers the routine takes as initial values (r13, r14, r21-r23,
// r26, r29, f31) are overwritten before they can reach the result on every path. What the cache trusts is that the
// game memory a rating reads does not change within one set-up beyond its inputs (every repeat on ref-week and
// multi-week returned the same result); a rating whose run draws from the generator is never stored.
//
// What a skipped call does not do: it leaves no stack bytes below the caller's stack pointer (the per-reader contract
// is waived for these calls; on ref-week only readers with no effect on memory or RNG saw different counts) and runs
// none of its callees. Memory outside the stacks and the imports stay identical on every capture that reaches
// set-up (ref-week, multi-week).
//
// Like the corrected rules (rule_fixes.hpp), the game runs it by default and everything that reproduces the original
// does not: replays and checkers never call initialize_rating_cache, and the app keeps it off in a session that
// reproduces the original. CM_RATING_CACHE overrides: 1/on, 0/off, or verify (every repeat runs the rating anyway and
// compares; a difference is printed, the run's result is used, and a summary is printed at exit).
#include <cstdint>

namespace cm::aot::match_man {
enum class RatingCacheMode : std::uint8_t { off, on, verify };
RatingCacheMode rating_cache_mode();
// At the app's start (run_probe, aot_probe.cpp), before the game runs. Prints the session's mode.
void initialize_rating_cache();

// Alive for one set_up_match: the calling thread's ratings are cached in a fresh table until it ends (nested scopes
// each start their own and give the outer one back).
class RatingCacheScope {
public:
    RatingCacheScope();
    ~RatingCacheScope();
    RatingCacheScope(const RatingCacheScope&) = delete;
    RatingCacheScope& operator=(const RatingCacheScope&) = delete;
private:
    void* outer;  // the enclosing scope's table, given back at the end
    void* own;    // this scope's table, or null with the cache off
};
}

// The per-set-up rating_c cache (match_man_rating_c_cache.hpp).
#include "match_man_rating_c_cache.hpp"
#include "match_man_rating_c_cache_detail.hpp"
#include "rule_fixes.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace cm::aot::match_man {
namespace {
std::optional<RatingCacheMode> override_from_environment() {
    const char* value = std::getenv("CM_RATING_CACHE");
    if (!value) return std::nullopt;
    const std::string_view word(value);
    if (word == "1" || word == "on") return RatingCacheMode::on;
    if (word == "0" || word == "off") return RatingCacheMode::off;
    if (word == "verify") return RatingCacheMode::verify;
    return std::nullopt;
}
// Set once at the app's start, before the game runs; the override also applies where initialize_rating_cache never
// runs (replays, checkers).
std::atomic<RatingCacheMode> mode{override_from_environment().value_or(RatingCacheMode::off)};
thread_local rating_cache::Table* current = nullptr;

struct VerifySummary {
    std::atomic<std::uint64_t> repeats{0}, differences{0};
    ~VerifySummary() {
        if (mode.load(std::memory_order_relaxed) != RatingCacheMode::verify) return;
        std::fprintf(stderr, "Rating cache verify: %llu repeats, %llu with a different result\n",
                     static_cast<unsigned long long>(repeats.load()), static_cast<unsigned long long>(differences.load()));
    }
} summary;
}

RatingCacheMode rating_cache_mode() { return mode.load(std::memory_order_relaxed); }
void initialize_rating_cache() {
    const auto chosen = override_from_environment().value_or(session_reproduces_original() ? RatingCacheMode::off : RatingCacheMode::on);
    mode.store(chosen);
    std::fprintf(stderr, "Rating cache: %s\n",
                 chosen == RatingCacheMode::on ? "on" : chosen == RatingCacheMode::verify ? "verify" : "off (the original's calls)");
}

RatingCacheScope::RatingCacheScope()
    : outer(current), own(rating_cache_mode() != RatingCacheMode::off ? new rating_cache::Table : nullptr) {
    if (own) current = static_cast<rating_cache::Table*>(own);
}
RatingCacheScope::~RatingCacheScope() {
    if (!own) return;
    delete static_cast<rating_cache::Table*>(own);
    current = static_cast<rating_cache::Table*>(outer);
}

namespace rating_cache {
Table* table() { return current; }
void verified(std::int32_t stored, std::int32_t computed, const Key& key) {
    summary.repeats.fetch_add(1, std::memory_order_relaxed);
    if (stored == computed) return;
    if (summary.differences.fetch_add(1, std::memory_order_relaxed) < 20)
        std::fprintf(stderr, "Rating cache verify: person %08x data %08x role %08x flags %08x club %08x: stored %d, computed %d\n",
                     key[0], key[1], key[3], key[4], key[5], stored, computed);
}
}
}

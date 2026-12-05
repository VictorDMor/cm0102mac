#pragma once
// The rating_c cache's table (match_man_rating_c_cache.hpp), for rating_c's entry and the cache itself.
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace cm::aot::match_man::rating_cache {
// The eight register arguments, then the caller's seven stack words at sp+0x38.
using Key = std::array<std::uint32_t, 15>;
struct KeyHash {
    std::size_t operator()(const Key& key) const noexcept {
        std::uint64_t hash = 0x9e3779b97f4a7c15ull;
        for (const auto word : key) {
            hash ^= word;
            hash *= 0xff51afd7ed558ccdull;
            hash ^= hash >> 32;
        }
        return std::size_t(hash);
    }
};
using Table = std::unordered_map<Key, std::int32_t, KeyHash>;
// The calling thread's table while a RatingCacheScope is alive and the cache is on, else null.
Table* table();
// Verify mode: a repeat's stored and computed results.
void verified(std::int32_t stored, std::int32_t computed, const Key& key);
}

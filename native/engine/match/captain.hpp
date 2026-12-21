#pragma once

#include <cstdint>

namespace cm::engine::match {

// Mix the full pair before taking a remainder. The player ID modulo 20
// already decides whether the manager can misjudge this candidate.
// The SplitMix64 finalizer is stateless and uses no match draws.
[[nodiscard]] constexpr std::int32_t captain_assessment_roll(std::uint32_t manager_id, std::uint32_t player_id) {
    std::uint64_t pair = (std::uint64_t(manager_id) << 32) | player_id;
    pair = (pair ^ (pair >> 30)) * 0xbf58476d1ce4e5b9ull;
    pair = (pair ^ (pair >> 27)) * 0x94d049bb133111ebull;
    pair ^= pair >> 31;
    // The five original steps give adjustments of +10%, +6%, +2%, -2% and -6%.
    return std::int32_t(pair % 5) * 4;
}

}  // namespace cm::engine::match

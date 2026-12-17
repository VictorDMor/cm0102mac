#pragma once
#include <cstdint>

namespace cm::engine::fixture_filter {
struct CompetitionId {
    std::int32_t value;
};

// The ordinary friendly is identified by record identity. Friendly cups
// occupy a reserved tail. The original tests only its lower bound.
struct FriendlyCups {
    static constexpr std::uint32_t reserved = 127;
    CompetitionId first;
    static constexpr FriendlyCups for_count(std::uint32_t count) { return {{std::int32_t(count - reserved)}}; }
    constexpr bool contains(CompetitionId id) const { return id.value >= first.value; }
};

// Look up only as far as the first match. The competition numbers come
// from the active database and the two lists deliberately differ.
enum class Competition { international_b, reserves, international_u21, spanish_lower, french_cfa, french_lower };

constexpr bool daily_candidate(auto&& is) {
    using enum Competition;
    return is(reserves) || is(french_cfa) || is(french_lower);
}

constexpr bool excluded_from_statistics(auto&& is) {
    using enum Competition;
    return is(international_b) || is(reserves) || is(international_u21) || is(spanish_lower) || is(french_cfa) ||
           is(french_lower);
}
} // namespace cm::engine::fixture_filter

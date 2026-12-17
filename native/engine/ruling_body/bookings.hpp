#pragma once
#include <cstdint>

namespace cm::engine::ruling_body {
inline constexpr std::uint32_t spare_rows = 100;

struct RowIndex {
    std::int32_t value;
    constexpr bool valid(std::int32_t capacity) const { return value >= 0 && value < capacity; }
};

struct PersonId {
    std::int32_t value;
    constexpr bool vacant() const { return value == -1; }
};

// Card resets can cover every occupied row or only members of one
// club. The all-clubs operation must not require a staff lookup.
template <class Club> struct CardReset {
    Club club{};
    constexpr bool applies(PersonId person, auto&& employer) const {
        return !person.vacant() && (club == Club{} || employer(person) == club);
    }
};

// Moving a person to a new ban transfers one positive duration.
// The rule is different from merging two held disciplinary records.
// The days field takes priority and even suppresses the matches read.
struct Carry {
    enum class Kind { none, days, matches } kind;
    int amount;
    static constexpr Carry previous(std::int16_t days, auto&& matches) {
        if (days > 0) return {Kind::days, days};
        const std::int8_t games = matches();
        if (games > 0) return {Kind::matches, games};
        return {Kind::none, 0};
    }
};
} // namespace cm::engine::ruling_body

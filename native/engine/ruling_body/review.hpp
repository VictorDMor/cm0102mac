#pragma once
#include "../discipline/suspension.hpp"

namespace cm::engine::ruling_body {
// A new hearing selects the incoming unit. If the existing ban has
// no counter in that unit (-1), start the counter from zero.
struct Hearing {
    std::int8_t matches;
    constexpr bool by_days() const { return matches == discipline::by_days; }
    static constexpr int merge(int current, int incoming) { return (current == -1 ? 0 : current) + incoming; }
};

struct Retention {
    int years;
    static constexpr Retention for_book(bool club_missing, auto&& nation_missing) {
        return {club_missing && nation_missing() ? 4 : 2};
    }
    constexpr bool expired(std::uint16_t start, std::uint16_t now) const { return int(now) - start >= years; }
};
} // namespace cm::engine::ruling_body

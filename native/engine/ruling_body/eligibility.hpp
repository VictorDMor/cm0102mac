#pragma once
#include <cstdint>
namespace cm::engine::ruling_body {
// Match positions include the fixture being queried. Exactly reaching
// the limit still suspends the player for that match. A day limit
// expires on the first day outside the half-open interval.
struct Suspension {
    bool general;
    constexpr bool applies(std::uint8_t flags) const { return !general || (flags & 0x40) != 0; }
    static constexpr bool covers_match(std::int8_t limit, std::int8_t served, std::int16_t position) {
        return limit >= served + position;
    }
    static constexpr bool covers_date(std::int16_t days, std::int32_t elapsed) { return elapsed < days; }
};

// For a future start, count only fixtures that use the same ruling
// body. -1 is not a shared body, even when both identifiers are -1.
struct ProjectedFixture {
    std::int8_t stage;
    constexpr bool counts(auto& schedule) const {
        if (stage != -1) return false;
        const auto prior = schedule.prior();
        if (prior < 0) return false;
        const auto target = schedule.target();
        if (target < 0) return false;
        const auto body = schedule.prior_body(prior);
        return body != -1 && body == schedule.target_body(target);
    }
};
} // namespace cm::engine::ruling_body

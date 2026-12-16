#pragma once
#include "schedules.hpp"
#include "positions.hpp"
#include <algorithm>

namespace cm::engine::training {

[[nodiscard]] constexpr bool personal(std::uint8_t flags) {
    return (flags & personal_bit) != 0;
}
[[nodiscard]] constexpr std::uint8_t mark_personal(std::uint8_t flags) {
    return flags | personal_bit;
}
[[nodiscard]] constexpr std::uint8_t clear_positions(std::uint8_t flags) {
    return flags & ~position_bit;
}

struct Weeks {
    static constexpr unsigned maximum = 30;
    static constexpr unsigned forced_positions = 1;
    std::uint16_t elapsed;
    bool forced;

    [[nodiscard]] constexpr bool due() const { return elapsed != 0 || forced; }
    [[nodiscard]] constexpr unsigned attributes() const { return std::min<unsigned>(elapsed, maximum); }
    [[nodiscard]] constexpr unsigned positions() const { return forced ? forced_positions : attributes(); }
};
[[nodiscard]] constexpr Weeks since(std::uint16_t week, std::uint16_t previous, std::int16_t forced) {
    return {std::uint16_t(week - previous), forced != 0};
}

[[nodiscard]] constexpr int training_load(std::int8_t intensity) {
    return 2 * (intensity + 30);
}
[[nodiscard]] constexpr int effective_load(int load, int adjustment) {
    return std::clamp<int>(std::int16_t(load + adjustment), 0, 200);
}
// A specialist takes a half-rate draw in goalkeeping and a quarter-rate
// draw in every other area. Other players consume no sample for this test.
[[nodiscard]] constexpr int participation(std::int8_t goalkeeping, unsigned area) {
    if (goalkeeping <= 18) return 0;
    return area == 4 ? 2 : 4;
}

struct WeeklyChange {
    int load;
    std::int8_t level;

    // Crossing 100 enables improvement. Below 110 a missed opportunity
    // can still lead to decline. Once the second improvement draw is
    // taken, it is final, including when it misses.
    template <class Trials> constexpr int evaluate(Trials& trials) const {
        if (load > 100 && trials.improving(210 - load) && trials.below_ceiling(level))
            return trials.improve(level) ? 1 : 0;
        if (load < 110 && trials.declining(load + 60) && level > -7 && trials.above_floor(level))
            return trials.decline(level) ? -1 : 0;
        return 0;
    }
};
[[nodiscard]] constexpr std::uint32_t change_bound(std::uint32_t distance) {
    return 2 * (distance + 7);
}
} // namespace cm::engine::training

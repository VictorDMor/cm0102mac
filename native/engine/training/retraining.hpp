#pragma once
#include <cstdint>

namespace cm::engine::training {

// Existing positions are considered from the front line backwards.
// Attacking midfield deliberately ignores the 0x20 and 0x08 bits.
struct Affinity {
    int points;
    std::uint16_t contributing_position = 0;
    bool tested_positions = false;
};
[[nodiscard]] constexpr Affinity affinity(std::int16_t request, std::uint16_t current) {
    if (request == 1 || current == 1) return {0};
    if (request == 64) return {20};
    if (request == 32) {
        if (current & 64) return {100, 64, true};
        return current & 16 ? Affinity{100, 16, true} : Affinity{30, 0, true};
    }
    struct Scores {
        int requested, forward, attacking, central, defensive, other;
    };
    constexpr Scores bands[] = {
        {16, 80, 130, 130, 130, 40},
        {8, 50, 70, 130, 130, 50},
        {4, 40, 40, 60, 100, 120},
        {2, 30, 50, 60, 120, 130},
    };
    for (const auto& row : bands) {
        if (request != row.requested) continue;
        if (current & 64) return {row.forward, 64, true};
        if (current & 32) return {row.attacking, 32, true};
        if (current & 16) return {row.central, 16, true};
        if (current & 8) return {row.defensive, 8, true};
        return {row.other, 0, true};
    }
    return {60};
}

struct AgeBand {
    int limit, bonus;
};
[[nodiscard]] constexpr AgeBand age_band(std::int8_t age) {
    if (age < 17) return {17, 50};
    if (age < 19) return {19, 40};
    if (age < 22) return {22, 30};
    if (age < 23) return {23, -20};
    return {23, -60};
}

struct StartingProgress {
    int threshold, learning, forgetting;
    [[nodiscard]] constexpr int points(bool learning_position) const {
        return learning_position ? learning : forgetting;
    }
};
[[nodiscard]] constexpr StartingProgress starting_progress(int base, std::int8_t aptitude) {
    const auto score = base + 2 * (aptitude - 10);
    constexpr StartingProgress periods[] = {{150, 5, -80}, {120, 7, -40}, {90, 10, -30},
                                            {60, 20, -20}, {40, 30, -10}, {20, 40, -7}};
    for (auto period : periods)
        if (score > period.threshold) return period;
    return {20, 80, -5};
}
} // namespace cm::engine::training

#include "captain.hpp"
#include <array>
#include <cstdint>
#include <iostream>

using cm::engine::match::captain_assessment_roll;

// Same player and different judges. Zero is a valid ID.
static_assert(captain_assessment_roll(0, 17) == 8);
static_assert(captain_assessment_roll(1, 17) == 4);
static_assert(captain_assessment_roll(2, 17) == 16);
static_assert(captain_assessment_roll(3, 17) == 12);
static_assert(captain_assessment_roll(8, 17) == 0);
static_assert(captain_assessment_roll(UINT32_MAX, UINT32_MAX) == 8);

int main() {
    // Among candidates with the same judging threshold, each manager
    // must still see all five adjustments across different player IDs.
    for (std::uint32_t manager = 0; manager < 100; ++manager) {
        for (std::uint32_t threshold = 2; threshold < 20; ++threshold) {
            std::array<bool, 5> seen{};
            for (std::uint32_t player = threshold; player < 10000; player += 20) {
                const auto roll = captain_assessment_roll(manager, player);
                if (roll < 0 || roll > 16 || roll % 4 != 0) return 1;
                seen[roll / 4] = true;
            }
            for (bool present : seen) if (!present) return 1;
        }
    }
    std::cout << "All five captain assessment adjustments reached at every eligible threshold\n";
}

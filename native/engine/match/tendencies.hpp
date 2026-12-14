#pragma once

#include <array>
#include <bit>
#include <cstdint>

namespace cm::engine::match::tendencies {

// Percentages are nominal. A neutral result skips the multiplication.
// The caller supplies each sample, including the later tests of one trait.
struct AttributeBands {
    unsigned above_15, below_6 = 100, below_10 = 100;

    [[nodiscard]] constexpr unsigned percent(const auto& read) const {
        if (read() > 15) return above_15;
        if (below_6 != 100 && read() < 6) return below_6;
        if (below_10 != 100 && read() < 10) return below_10;
        return 100;
    }
};

// The second rating tests < 10 *before* the lower band. Only a changing
// sample can reach the 90% adjustment.
[[nodiscard]] constexpr unsigned low_band_last(const auto& read, unsigned above_15, int lower_limit) {
    if (read() > 15) return above_15;
    if (read() < 10) return 95;
    return read() < lower_limit ? 90 : 100;
}

[[nodiscard]] constexpr unsigned high_bands_first(const auto& read, unsigned above_15, unsigned below_6) {
    if (read() > 15) return above_15;
    if (read() > 10) return 102;
    return read() < 6 ? below_6 : 100;
}

// A sum wraps to a signed byte before the first comparison.
[[nodiscard]] constexpr unsigned pair_percent(std::int8_t sum) {
    return sum > 35 ? 102 : sum < 10 ? 90 : sum < 20 ? 98 : 100;
}

[[nodiscard]] constexpr unsigned second_percent(std::int8_t sum) {
    if (sum > 75) return 108;
    if (sum > 65) return 105;
    if (sum > 50) return 102;
    if (sum > 35) return 100;
    return sum > 25 ? 98 : 92;
}

[[nodiscard]] constexpr unsigned third_percent(std::int8_t sum) {
    if (sum > 75) return 108;
    if (sum > 65) return 105;
    if (sum > 50) return 102;
    return sum < 10 ? 65 : sum < 25 ? 85 : 95;
}

// The stat bonuses and the contribution to the side have different
// priorities for a player with several roles. The second bonus can be 1.25%.
struct StatWeights {
    unsigned first, second, third;  // basis points
};
[[nodiscard]] constexpr StatWeights stat_weights(unsigned roles) {
    const unsigned first = (roles & 6) ? 1000 : (roles & 8) ? 280 : 100;
    if (roles & 64) return {first, 1000, 2000};
    if (roles & 32) return {first, 2600, 1100};
    if (roles & 16) return {first, 2100, 600};
    if (roles & 8) return {first, 125, 150};
    return {first, 100, 100};
}

struct Contribution {
    unsigned morale_loss, morale_percent;
    // One weight per side tendency, in thousandths. Zero skips the update.
    std::array<unsigned, 7> weights;
};
inline constexpr std::array<Contribution, 8> contributions{{
    { 3, 120, { 160,    0,    0, 2000, 100,    0, 160}},
    {13,  90, {1050,  200,  100,  250, 500,  750, 500}},
    {13,  90, {1000,  150,  100,  200, 500,  750, 500}},
    {12,  85, { 850,  255,  235,  150, 500,  750, 500}},
    { 8,  95, { 400,  750,  680,   50, 500,  750, 500}},
    {11, 105, { 150, 1200,  950,   20, 500,  750, 350}},
    {25, 115, {  50, 1020, 1500,   20, 500, 1500, 200}},
    { 0, 100, {}}
}};
[[nodiscard]] constexpr unsigned contribution_index(unsigned roles) {
    // First set bit wins. Bit seven is the no-contribution row.
    return std::countr_zero(roles | 128u);
}

[[nodiscard]] constexpr bool low_rated_fixture(const auto& first_rating) {
    // Both tests are of the first team's rating, even on the away side.
    return first_rating() < 2500 && first_rating() < 2500;
}

[[nodiscard]] constexpr std::int16_t rating_gap(std::int16_t first, std::int16_t second) {
    return std::int16_t(int(first) - int(second));
}

// Report each adjustment separately in write order. Each truncates to a
// signed halfword, so successive multipliers cannot be combined.
constexpr void adjust_home(int gap, const auto& scale) {
    if (gap > 1000) {
        scale(1, 1020); scale(2, 1020); scale(0, 1020);
    } else if (gap > -250) {
        scale(1, 1020); scale(2, 1010); scale(0, 1010);
    } else {
        scale(0, 1020); scale(1, 975);
    }
}

constexpr void adjust_guarded_home(int gap, const auto& guarded, const auto& scale) {
    if (gap <= 250) return;
    if (!guarded()) scale(2, gap > 750 ? 1020 : 1010);
    scale(0, gap > 1250 ? 1050 : gap > 750 ? 1030 : 1020);
}

constexpr void adjust_away(int gap, const auto& guarded, const auto& scale) {
    if (gap >= -750 || guarded()) return;
    scale(2, 1020); scale(0, 1010);
}

}  // namespace cm::engine::match::tendencies

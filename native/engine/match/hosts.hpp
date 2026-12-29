#pragma once
#include <cstdint>

namespace cm::engine::match::host {
constexpr int fixed = -3, pending = -2, bidding = -1;
constexpr int bid_lead = 8, decision_lead = 5;

constexpr bool scheduled(std::uint16_t edition, std::uint16_t requested) {
    return !edition || edition == requested;
}

// A season query can show the leading bid. The undated lookup only
// accepts a fixed venue or a decision that has already been made.
constexpr bool confirmed(int slot) { return slot >= 0 || slot == fixed; }
constexpr bool visible(int slot, bool preview) {
    return confirmed(slot) || slot == bidding || preview;
}
constexpr bool needs_draw(int slot) { return slot == bidding || slot == pending; }
constexpr bool expired(std::uint16_t edition, std::uint16_t current) {
    return edition && edition < current;
}
constexpr int spread(int sample) { return sample % 70 - 35; }
} // namespace cm::engine::match::host

#pragma once
#include <cstdint>

namespace cm::engine::ruling_body {
enum class Side { home, away };
struct Participation {
    static constexpr int team_size = 50, lineup = 20, starters = 11;
    static constexpr bool listed(int position, auto&& appearance) { return position < starters || appearance() != -1; }
    static constexpr bool registered(std::int32_t id, std::int32_t count) { return id < count; }
    static constexpr bool excluded(std::uint8_t contract) { return (std::int8_t(contract) >> 2) == 5; }
};
// Special fixtures suppress routine bookings. Only the designated
// competition can still refer a serious dismissal to its rulebook.
// Accessors stay lazy because a later decision may observe a change
// made while reviewing an earlier player.
struct Referral {
    bool restricted;
    constexpr bool accepts(auto& event) const {
        return !restricted || (event.designated() && event.dismissals() != 0 && event.cautions() < 2 &&
                               (event.reason(0) >= 10 || event.reason(1) >= 10));
    }
};
} // namespace cm::engine::ruling_body

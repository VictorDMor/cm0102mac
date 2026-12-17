#pragma once
#include "positions.hpp"

namespace cm::engine::virtual_staff {
inline constexpr unsigned minimum_available = 30;
inline constexpr unsigned position_count = 8;

// Withdrawal clears both tactical links. The staff count includes
// blocked and injured players. A player without a natural position
// is still available, but never increments a position's count.
constexpr void assess_player(auto& squad) {
    if (squad.withdraw_temporary() || squad.empty()) return;
    if (squad.unavailable() || !squad.belongs()) return;
    squad.count_selection();
    if (squad.injured() || squad.suspended()) return;
    squad.count_position();
}

// The threshold directs the deallocation call. Both paths return
// success, even when a side still needs players.
constexpr bool complete(auto& squad) {
    return squad.available() >= minimum_available && squad.enough_keepers();
}
} // namespace cm::engine::virtual_staff

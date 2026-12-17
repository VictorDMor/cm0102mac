#pragma once
#include <cstdint>

namespace cm::engine::virtual_staff {
enum class Side { home, away };
constexpr int minimum_squad = 15;

// A supplied slot takes precedence over either club's human manager.
constexpr std::int16_t choose_slot(std::int16_t given, auto managed, auto reservation) {
    if (given != -1) return given;
    if (managed(Side::home)) return reservation(Side::home);
    if (managed(Side::away)) return reservation(Side::away);
    return -2;
}

// Only the first failed setup rolls back. The retry publishes both
// sides and the fixture without attempting another rebuild.
constexpr void prepare_match(auto& match) {
    if (match.registered()) return;
    match.reserve_slot();
    match.fill(Side::home);
    match.fill(Side::away);
    match.publish();
    if (!match.retry() && !match.enough()) {
        match.report();
        match.discard();
        match.rebuild();
    }
}
} // namespace cm::engine::virtual_staff

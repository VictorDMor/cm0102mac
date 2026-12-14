#pragma once
#include <cstdint>

namespace cm::engine::match::events {

// Read fields only as the rules need them. On a failed exact match the
// second test uses the same side but consults the player and context again.
template<class Participants> constexpr bool same_actor(Participants& pair) {
    return pair.same_side() && pair.same_player();
}

template<class Participants> constexpr bool compatible(Participants& pair) {
    if (same_actor(pair) && pair.same_partner_side() && pair.same_partner_player()) return true;
    return same_actor(pair) && (pair.first_without_partner() || pair.second_without_partner());
}

// A classification carries the boundary that decided it. Codes are signed
// 16-bit values, including when the caller supplies a wider argument.
struct Classification {
    int value;
    std::int16_t boundary;
};

constexpr Classification classify(std::int16_t code) {
    if (code > 8070 && code < 8126) return {0, 8126};
    if (code > 8225 && code < 8400) return {1, 8400};
    if (code >= 8496) {
        if (code == 8510) return {-2, 8510};
        if (code > 8510) return {code == 8519 ? -2 : 0, 8519};
        return {code < 8498 ? -1 : 0, 8498};
    }
    if (code == 8053) return {-1, 8053};
    if (code > 8053) return {code == 8057 ? -1 : 0, 8057};
    if (code >= 8008) return {0, 8008};
    return {code >= 8006 ? 1 : 0, 8006};
}
} // namespace cm::engine::match::events

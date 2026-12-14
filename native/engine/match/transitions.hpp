#pragma once
#include <cstdint>

namespace cm::engine::match::events {

// The queue holds twelve packets. Its cursor names the next write, and
// the original narrows the previous position to a signed byte.
constexpr int previous_slot(std::int16_t next) { return next ? std::int8_t(next - 1) : 11; }

// A positive code replaces the incoming description. Negative codes are
// instructions to the emitter. Zero can leave the queue alone or amend the
// previous event in place. Do not consume a draw until its rule is reached.
enum class Update { none, inherit, exchange, pair, pair_with_detail, amend, amend_variant };
struct Transition {
    std::int16_t code;
    Update update = Update::none;
    constexpr Transition(std::int16_t code, Update update = Update::none) : code(code), update(update) {}
};

struct Sequence {
    std::int16_t previous, current;
    std::int8_t last_player, direction;
};

constexpr bool in_series(std::int16_t code) { return code >= 0x2021 && code <= 0x20d0; }
constexpr bool valid_detail(std::int32_t value) { return value >= 1 && value <= 20; }
constexpr bool repeatable(std::int16_t code) {
    return code >= 0x1f4b && code <= 0x1f53 && code != 0x1f4d;
}
constexpr bool retain_previous(std::int16_t code) {
    return code == 0x1f73 || (code >= 0x20b9 && code <= 0x20c4) || code == 0x20d0 || code == 0x1f80;
}

template<class Context>
constexpr Transition select_transition(Sequence seq, Context& event) {
    const auto [previous, current, last_player, direction] = seq;
    const auto inherit = [](std::int16_t code) { return Transition{code, Update::inherit}; };
    const bool open_range = current > 0x1f86 && current < 0x1fbe;
    if (current == 0x1f6f && event.current_player() == last_player) return 0x21bb;
    if (current == 0x1f92 && (previous == 0x1f6c || previous == 0x1f6e)) return -0x1f9c;
    if (previous == 0x1f7d && event.changed_player() && current == 0x1f46) return -0x219d;
    if (previous == 0x1f7e && (open_range || (current == 0x1f5f && direction))) return {0x219c, Update::amend_variant};
    if (previous == 0x1f40 && open_range) return {0x219b, Update::amend};
    if (previous == 0x1f44 && current == 0x1f43) return inherit(0x213f);
    if (previous == 0x1f69 && current == 0x1f9d && event.third() == 0) return 0x2198;

    if (in_series(previous) &&
        (current == 0x1f46 || current == 0x213e || current == 0x1f60 || current == 0x1f5f)) {
        const auto earlier = event.other_player();
        if (earlier && ((direction == -1 && *earlier == 1) || (direction == 1 && *earlier == 0))) return -0x2178;
    }
    if (previous == 0x1f6f && current == 0x1f46 && event.changed_player() && direction)
        return {0x2177, Update::pair};

    // Each actor test belongs to a particular pair. A failed test can
    // still reach the later pairing rules, including their random draws.
    if (current == 0x1f46) {
        switch (previous) {
        case 0x2111: if (event.same_actor()) return inherit(0x2140); break;
        case 0x210f: if (event.same_actor()) return inherit(0x2141); break;
        case 0x1fe6: case 0x1fe7: if (event.same_actor()) return inherit(0x2142); break;
        case 0x213e: case 0x1f71: if (event.same_actor()) return inherit(current); break;
        case 0x1f41: return inherit(current);
        }
    }
    if (previous == 0x213e && current == 0x1f41) return inherit(previous);
    if (previous == 0x2113 && current >= 0x1f86 && current <= 0x1fbe &&
        event.third() == 0 && event.same_actor()) return inherit(current);
    if (previous == 0x1f47 && (current == 0x1f44 || current == 0x1f43) && event.same_actor()) return inherit(current);
    if (previous == 0x1f4d && current == 0x1f4a && event.odd() && event.compatible()) return inherit(current);
    if (previous == 0x1f43 && current == 0x1f9d && event.odd()) return inherit(previous);
    if (previous == 0x1f47 && (current == 0x1f45 || current == 0x20de) && event.same_actor()) return inherit(current);
    if ((previous == 0x1f62 || previous == 0x1f63 || previous == 0x2150) && current == 0x1f46 && event.same_actor())
        return inherit(previous);
    if (previous == 0x1f5d && current == 0x1f6f) return inherit(0x2143);
    if (in_series(previous) && current == 0x1f46 && event.partner_is_actor()) return inherit(previous);
    if (previous == 0x1f60 && current == 0x1f6f) return inherit(current);
    if (previous == 0x1f46 && current == 0x1f70) return inherit(current);
    if ((previous == 0x1f84 || previous == 0x1f85) && current == 0x1f75 && event.third() != 0)
        return inherit(previous == 0x1f84 ? 0x2144 : 0x2145);
    if (previous == 0x1f80 && current == 0x1f46 && event.odd() && event.previous_player_changed())
        return {0x2146, Update::pair_with_detail};
    if ((previous == 0x213e || previous == 0x1f5e) && current == 0x1f46 &&
        event.fifth() != 0 && !event.previous_player_changed() && !event.same_actor_after_draw())
        return {0x2147, Update::pair_with_detail};
    if ((previous == 0x2148 || previous == 0x214a || previous == 0x214c) && (current == 0x1f60 || current == 0x1f5f))
        return inherit(std::int16_t(previous + 1));

    if (in_series(previous)) {
        if (in_series(current) && valid_detail(event.current_detail()) && valid_detail(event.previous_detail()) &&
            event.reversed_sides()) return {0x214e, Update::exchange};
        if (current == 0x1f47) {
            const auto detail = event.draw_detail();
            // The range check restricts this draw to 2..21.
            if (valid_detail(detail) && event.draw(22 - detail) && event.partner_is_actor()) return inherit(previous);
        }
    }
    if (previous == 0x214f && current == 0x1f92) return inherit(previous);
    if ((previous == 0x213e || previous == 0x1f71 || previous == 0x1f72) && current == 0x1f75) return inherit(0x2151);
    // The 0x1f40 / 0x1f9d pair already amended the previous packet
    // via open_range. Its later copy branch is unreachable.
    if (previous == 0x2021 && (current == 0x1f62 || current == 0x1f63 || current == 0x2150)) return -0x2153;
    if (previous == 0x1f55 && current == 0x1f40) return -0x2152;
    if (previous == 0x2113 && (current == 0x1f62 || current == 0x2150)) return -0x2153;
    if (in_series(previous) && current == 0x1f70 && !event.previous_player_changed()) return -0x2157;
    if (current >= 0x2076 && current <= 0x20d0 && previous == 0x2113 && event.same_actor()) return -0x2159;
    if (previous >= 0x215a && previous <= 0x215f && current == 0x1f70) return -0x2157;
    if (previous == 0x1f70 && current == 0x1f76 && event.previous_player_changed()) return inherit(0x2165);
    if (previous == 0x2150 && current == 0x1f75) return inherit(0x2151);
    if (repeatable(previous) && repeatable(current) && event.odd()) return -0x2169;
    if (previous == 0x216e && current == 0x1f44 && event.same_actor()) return previous;
    if ((previous == 0x1f80 || previous == 0x2131 || previous == 0x2130) && current == 0x1f46) return inherit(previous);
    if (retain_previous(previous) && (current == 0x1f46 || current == 0x1f47)) return inherit(previous);
    return 0;
}
} // namespace cm::engine::match::events

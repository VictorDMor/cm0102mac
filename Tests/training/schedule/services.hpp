#pragma once
#include "fixture.hpp"

namespace cm::checks::schedule {
inline constexpr Word phrase = 0x10727890, length = 0x1077dbd0, clear = 0x10778300, copy_name = 0x1077dc10;
inline constexpr Word split = 0x10739890, source = 0x10768810, format = 0x1077b720, alert = 0x10769b60;
inline Word dialog(State& state, Word target, unsigned i) {
    guest::Cpu c(state);
    switch (target) {
    case split:
        require(c.r(3) == pool + 0x1b4 && !c.r(4) && !c.r(5), "assertion source");
        c.put8(c.r(6), 0x45);
        c.put8(c.r(7), 0x53);
        break;
    case source:
        return 0x11122233;
    case format:
        require(c.r(3) == messages && c.r(4) == pool + 0x1ca && c.r(5) == 0x11122233 && c.u8(c.r(6)) == 0x45 &&
                    c.u8(c.r(7)) == 0x53,
                "assertion message");
        c.put32(messages, c.r(8));
        break;
    case alert:
        require(c.r(3) == pool + 0x1d7 && c.r(4) == messages && !c.r(5), "assertion dialog");
        c.put32(toc - 0x7bac, running + 1);
        break;
    default:
        throw std::runtime_error("unknown assertion dependency");
    }
    return 0x4500 + i;
}

inline void interrupt_calls(const State& state, Rewrite run, const Reply& service, unsigned count) {
    for (unsigned i = 1; i <= count; ++i) suite.compare(state, run, {.reply = service, .stop_at = i});
}
} // namespace cm::checks::schedule

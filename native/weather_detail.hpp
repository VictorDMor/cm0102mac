#pragma once
// WEATHER.CPP: what the unit's C++ files share. The unit's TOC cells, the callees it dispatches and the pooled generator as the unit inlines it.
#include "guest_abi.hpp"
#include "weather.hpp"

namespace cm::aot::weather::detail {
using guest::Cpu;
namespace toc {
inline constexpr std::int32_t rng_salt = -0x7b90, rng_start = -0x7b8c, rng_end = -0x7b88, rng_cursor = -0x7b84,  // the pool's cells
    doubles = -0x4a9c,           // the unit's doubles: 0.5 (+0), the integer bias 2^52 + 2^31 (+8), 0.8 (+0x18)
    zone_table = -0x4aa0,        // 0x104339b0's seven-word jump table (tools/weather_audit.py pins it)
    slot_count = -0x7558,        // a cell holding the address of the number of states
    nations = -0x7b44,           // the nation table (nation_row::size bytes each)
    date = -0x7b80,              // the current date: a pointer to {day, year}
    finance = -0x7ab8;           // a cell holding the address of the finance object's pointer
}
namespace routine {
inline constexpr std::uint32_t refill = 0x1077b770, fixture_weather = 0x10433410, zone_temperature = 0x104339b0, key_nation = 0x10191fd0,
    finance_object = 0x10103510, finance_check = 0x100f55b0;
}

// The pooled generator as this unit inlines it: the cursor (a cell holding the address of the next sample) moves two bytes; past the pool's
// last sample it returns to the first and the salt is renewed from the generator (its low 16 bits). A draw is the sample halfword plus the
// salt; the routines test it for divisibility or take it modulo a bound.
struct Pool {
    Cpu& c;
    std::uint32_t salt, start, end, cursor;
    explicit Pool(Cpu& cpu)
        : c(cpu), salt(cpu.toc(toc::rng_salt)), start(cpu.toc(toc::rng_start)), end(cpu.toc(toc::rng_end)), cursor(cpu.toc(toc::rng_cursor)) {}
    // `back` is the address after the original's `bl 0x1077b770` of this site (the callee saves it); `hold` runs just before the call and
    // puts the registers the original holds there in place.
    template <class Hold> void advance(std::uint32_t back, Hold&& hold) const {
        const auto next = c.u32(cursor) + 2;
        c.put32(cursor, next);
        if (next > c.u32(end)) {
            c.put32(cursor, start);
            hold();
            c.call(routine::refill, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
    }
    void advance(std::uint32_t back) const { advance(back, [] {}); }
    // The sample at the cursor plus the salt (a signed word: the sum of a halfword and a word, wrapping).
    std::int32_t sum() const { return std::int32_t(std::uint32_t(c.u16(c.u32(cursor))) + c.u32(salt)); }
    // Whether the draw is a multiple of `divisor` (the original's multiply-and-subtract, or the shifted form for a power of two, both exact
    // for a signed sum).
    bool divisible(std::int32_t divisor) const { return sum() % divisor == 0; }
};
}

#pragma once
// MATCH_OFFICIAL.CPP: what the unit's C++ files share. The pooled generator as the unit's routines inline it.
#include "guest_abi.hpp"

namespace cm::aot::match_official::detail {
using guest::Cpu;
namespace toc {
inline constexpr std::int32_t rng_salt = -0x7b90, rng_start = -0x7b8c, rng_end = -0x7b88, rng_cursor = -0x7b84;
}
constexpr std::uint32_t refill = 0x1077b770;

// The pooled generator as this unit inlines it: the cursor (a cell holding the address of the next sample) moves two bytes;
// past the pool's last sample it returns to the first and the salt is renewed from the generator (its low 16 bits). A draw is
// the sample halfword plus the salt taken modulo the bound.
struct Pool {
    Cpu& c;
    std::uint32_t salt, start, end, cursor;
    explicit Pool(Cpu& cpu)
        : c(cpu), salt(cpu.toc(toc::rng_salt)), start(cpu.toc(toc::rng_start)), end(cpu.toc(toc::rng_end)), cursor(cpu.toc(toc::rng_cursor)) {}
    // `back` is the address after the original's `bl 0x1077b770` of this site (the callee saves it).
    void advance(std::uint32_t back) const {
        const auto next = c.u32(cursor) + 2;
        c.put32(cursor, next);
        if (next > c.u32(end)) {
            c.put32(cursor, start);
            c.call(refill, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
    }
    std::int32_t sum() const { return std::int32_t(std::uint32_t(c.u16(c.u32(cursor))) + c.u32(salt)); }
    // The draw below a bound that is not 0 and below 0x10000 in magnitude (divw, mullw, subf, then the sign of the bound).
    // A bound of -1 divides everything (INT_MIN / -1 wraps to a remainder of 0).
    std::int32_t draw(std::int32_t bound, std::uint32_t back) const {
        advance(back);
        const auto total = sum();
        const std::int32_t rest = bound == -1 ? 0 : total % bound;
        return bound > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
    }
};
}

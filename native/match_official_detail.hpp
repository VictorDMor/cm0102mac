#pragma once
// MATCH_OFFICIAL.CPP: what the unit's C++ files share. The pooled generator as the unit's routines inline it.
#include "guest_abi.hpp"
#include <bit>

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

// The double the original builds on its frame from a signed integer: the high word 0x43300000 beside the integer with its sign bit
// flipped (the bias, the unit's table entry 0x08, is subtracted by the caller).
inline double biased(std::int32_t value) {
    return std::bit_cast<double>((std::uint64_t(0x43300000u) << 32) | (std::uint32_t(value) ^ 0x80000000u));
}
inline std::int32_t low_word(std::uint64_t bits) { return std::int32_t(std::uint32_t(bits)); }
// divw, mullw and subf as the generated pages lower them, then the sign of the bound last. A zero divisor does not trap on the PowerPC and the
// generator proves the quotient is only multiplied by the same divisor (tools/compile_recomp.py quotient_free_divisions), so the remainder
// is the dividend itself; INT_MIN / -1 wraps.
inline std::int32_t oriented_remainder(std::int32_t sum, std::int32_t bound) {
    const auto quotient = bound == 0 ? 0 : std::int32_t(std::uint32_t(std::int64_t(sum) / bound));
    const auto rest = std::int32_t(std::uint32_t(sum) - std::uint32_t(quotient) * std::uint32_t(bound));
    return bound > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
}
}

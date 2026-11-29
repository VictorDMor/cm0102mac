#pragma once
// GAME.CPP: the pooled generator's draw as the unit's routines inline it (the middle and squad blocks): the original's call sites hold the
// cursor step, the refill and the remainder in line, and call the draw 0x10119e90 itself only for the second level of the large arm.
#include "aot_runtime.hpp"
#include "game_unit_detail.hpp"
#include <bit>

namespace cm::aot::game_unit {
// divw as the generated code has it (aot_runtime.hpp's divide_signed): a zero divisor faults, INT_MIN / -1 wraps.
inline std::int32_t divide(std::int32_t dividend, std::int32_t divisor) {
    return std::int32_t(std::uint32_t(divide_signed<4>(std::uint32_t(dividend), std::uint32_t(divisor))));
}
// The compiler's `sample % limit` (divw, mullw, subf) with the sign of the limit: the remainder, negated for a limit below zero. The limit is not 0.
inline std::int32_t oriented_remainder(std::int32_t sum, std::int32_t limit) {
    const auto rest = std::int32_t(std::uint32_t(sum) - std::uint32_t(divide(sum, limit)) * std::uint32_t(limit));
    return limit > 0 ? rest : std::int32_t(0u - std::uint32_t(rest));
}

// The pooled generator's cells as a routine holds them in registers: the salt's cell, the first sample's address, the cell of the last sample's
// address and the cell of the cursor.
struct Pool { std::uint32_t salt, start, end, cursor; };
// The next sample plus the salt: the cursor moves two bytes on; past the pool's last sample it returns to the first and the salt is drawn afresh
// (0x1077b770, whose return address in the original is `refill_back`).
inline std::int32_t next_sample(Cpu& c, Kept& k, const Pool& pool, std::uint32_t refill_back) {
    const auto end = c.u32(pool.end);
    const auto next = c.u32(pool.cursor) + 2;
    c.put32(pool.cursor, next);
    if (next > end) {
        c.put32(pool.cursor, pool.start);
        k.sync();
        c.put32(pool.salt, invoke(c, 0x1077b770, refill_back) & 0xffff);
    }
    return std::int32_t(c.u16(c.u32(pool.cursor)) + c.u32(pool.salt));
}
// The draw below a limit that is not 0 and not beyond +-0xffff.
inline std::int32_t draw_small(Cpu& c, Kept& k, const Pool& pool, std::int32_t limit, std::uint32_t refill_back) {
    return oriented_remainder(next_sample(c, k, pool, refill_back), limit);
}
// The draw below a limit that is not 0 and may be beyond +-0xffff (a word): the inlined first level of the original, whose second level is the draw
// 0x10119e90 called at `call_back` (r3 = limit * 10 / 0xffff, wrapped in a word). The register `result` of the routine holds the first level's quotient
// at that call. `constants` is the register that holds the unit's table of doubles.
inline std::int32_t draw_word(Cpu& c, Kept& k, const Pool& pool, std::int32_t limit, unsigned result, std::uint32_t constants, std::uint32_t refill_back,
                       std::uint32_t call_back, bool leave_registers = false) {
    const auto first = next_sample(c, k, pool, refill_back);
    if (limit >= -0xffff && limit <= 0xffff) return oriented_remainder(first, limit);
    Fpu fp(c);
    const auto from_signed = [&](std::int32_t value) {
        return fp.fsub(std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | (std::uint32_t(value) ^ 0x80000000u)), c.f64(constants + 8));
    };
    const auto taken = std::int32_t(std::uint32_t(first) - std::uint32_t(divide(first, 0xffff)) * 0xffffu);
    const auto scale = fp.fdiv(from_signed(limit), c.f64(constants));
    const auto scaled = std::uint32_t(fp.fctiwz(0, fp.fmul(scale, from_signed(taken))));
    const auto second_limit = divide(std::int32_t(std::uint32_t(limit) * 10), 0xffff);
    k[result] = scaled;
    k.sync();
    // The second level (a draw below at most 0x8000) leaves r4-r8 as they come in, so a routine whose later callees compare them (the chain step's pointer-call glue)
    // asks for the first level's: r4 the remainder with its sign bit flipped, r5 0xffff, r6 the sign of the sum, r7 the sum, r8 the sample.
    if (leave_registers)
        c.set({{4, std::uint32_t(taken) ^ 0x80000000u}, {5, 0xffff}, {6, first < 0 ? 1u : 0u}, {7, std::uint32_t(first)}, {8, c.u16(c.u32(pool.cursor))}});
    enter(c, call_back, {std::uint32_t(second_limit)});
    const auto second = pooled_draw(c, second_limit);
    auto value = std::int32_t(scaled + std::uint32_t(divide(second + 5, 10)));
    if (value > std::int32_t(std::uint32_t(limit) - 1)) value = std::int32_t(std::uint32_t(limit) - 1);
    return value;
}
}

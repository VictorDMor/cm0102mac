// WEATHER.CPP, the daily drift: 0x10433080, native-first.
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP` on ref-week: no routine of the unit leaves bytes a reader reads, and
// the unit's three readers are in 0x10433410 and 0x104339b0): this routine leaves none and reads none. Its locals (the biased doubles
// the original builds at sp+0x38..0x44) are native; the frame has the original's size, so the pool's refill saves its registers where the
// original's callee does.
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include <bit>

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;

// The double the original builds on its frame from a signed integer: the high word 0x43300000 beside the integer with its sign bit flipped (the
// unit's bias, the second double of its table, is subtracted by the caller).
double biased(std::int32_t value) {
    return std::bit_cast<double>((std::uint64_t(0x43300000u) << 32) | (std::uint32_t(value) ^ 0x80000000u));
}
}

void drift(Cpu& c, std::uint32_t object) {
    Frame frame(c, 0x10433080, 0x80, {.first_gpr = 20});
    const auto doubles = c.toc(toc::doubles);          // r23
    const Pool pool(c);                                // r24..r27: the salt, the pool's start and end and the cursor (cells)
    const auto slot_count = c.toc(toc::slot_count);    // r28
    if (c.u32(object + object::states) == 0) return;
    guest::Fpu fp(c);
    std::uint32_t number = 0;                          // r21: the slot; r22 is its offset, four bytes each
    // The registers the original holds when it calls the pool's refill: the callee saves them.
    const auto hold = [&] {
        c.set({{20, object}, {21, number}, {22, number * state::size}, {23, doubles}, {24, pool.salt}, {25, pool.start}, {26, pool.end},
               {27, pool.cursor}, {28, slot_count}, {29, 0x51eb851fu}, {30, 0x43300000u}, {31, 0x66666667u}});
    };
    // r5-r7 at the return (the caller reads them): from the last slot's last draws.
    bool ran = false;
    std::uint32_t left_5 = 0, left_6 = 0, left_7 = 0;
    for (; std::int32_t(number) < c.i32(slot_count); ++number) {
        ran = true;
        const auto offset = number * state::size;
        // Bytes 0..2: each moves to half of (itself plus a draw below 100, signed) and stays within 0..100.
        constexpr std::uint32_t backs[3] = {0x104330f8, 0x104331bc, 0x10433284};
        for (std::uint32_t k = 0; k < 3; ++k) {
            pool.advance(backs[k], hold);
            const auto states = c.u32(object + object::states);
            const auto sample = pool.sum();
            const auto before = std::int32_t(c.i8(states + offset + k));
            const auto moved = before + std::int32_t(std::int16_t(sample % 100));
            const auto bias = c.f64(doubles + 8);
            const auto half = c.f64(doubles);
            const auto bits = fp.fctiwz(0, fp.fmul(half, fp.fsub(biased(moved), bias)));
            c.put8(states + offset + k, std::uint32_t(bits));
            if (k == 2) { left_6 = std::uint32_t(sample); left_7 = std::uint32_t(before); }
            const auto after = c.u32(object + object::states);
            const auto value = c.i8(after + offset + k);
            if (value < 0) c.put8(after + offset + k, 0);
            else if (value > 100) c.put8(after + offset + k, 100);
        }
        // Byte 3: one day in ten it is redrawn below 3 (a signed remainder, as the original stores it).
        pool.advance(0x1043334c, hold);
        left_5 = c.u32(pool.cursor);
        if (pool.divisible(10)) {
            pool.advance(0x1043339c, hold);
            const auto states = c.u32(object + object::states);
            const auto redraw = pool.sum();
            c.put8(states + offset + state::wind, std::uint32_t(redraw % 3));
            left_5 = std::uint32_t((std::int64_t(0x55555556) * redraw) >> 32);
            left_6 = std::uint32_t(redraw);
        }
    }
    if (ran) c.set({{5, left_5}, {6, left_6}, {7, left_7}});
}
}

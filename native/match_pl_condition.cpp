#include "match_pl_detail.hpp"
#include "guest_fpu.hpp"
#include "native_fp.hpp"
#include <bit>

namespace cm::aot::match_pl {
using namespace guest;

// 0x102393c0, native-first (2026-12-05): native locals and native_fp arithmetic, the same operations in the same
// order and precision, no CR, FPSCR status or register images. The frame keeps the original's prologue saves, LR
// word and back chain; r25-r31 hold the original's values from before the first call out (refresh_attributes saves
// them in its frame), and the conversion words go to the frame as the original stores them. The pow import gets
// r3-r5 as the original leaves them. Callers read nothing back (register_contract.py --after).
void refresh_condition(Cpu& c, std::uint32_t player) {
    Frame frame(c, 0x102393c0, 0x60, {.first_gpr = 25});
    const auto doubles = c.toc(-0x51e8), seed = c.toc(-0x7b90), begin = c.toc(-0x7b8c), end = c.toc(-0x7b88),
               cursor = c.toc(-0x7b84), singles = c.toc(-0x51e0);
    keep(c, {{30, doubles}, {29, player}, {25, seed}, {26, begin}, {27, end}, {28, cursor}, {31, singles}});
    enter(c, 0x102393f0, {player}); refresh_attributes(c, player);
    native_fp::Arithmetic fp(c);
    // The pooled draw: one roll in eleven refreshes the condition.
    const auto next = c.u32(cursor) + 2;
    const auto last = c.u32(end);
    c.put32(cursor, next);
    if (next > last) {
        c.put32(cursor, begin); c.call(0x1077b770, 0x10239410); c.put32(seed, c.r(3) & 0xffff);
    }
    const auto at = c.u32(cursor), bias = c.u32(seed);
    const auto sum = std::int32_t(std::uint32_t(c.u16(at)) + bias);
    if (sum % 11 != 0) return;

    // The exertion drops toward a quarter of (stamina + half the drift trait + 10).
    const auto drift_trait = std::int32_t(c.i8(player + 0x103));
    const auto profile = c.u32(player + 0x70);
    const auto exertion = std::int32_t(c.i8(player + 0x102));
    const auto raw_stamina = c.u8(profile + 0x25);
    const auto combined = std::int32_t(std::int8_t(raw_stamina)) + drift_trait / 2;
    if (exertion > (combined + 10) / 4) c.put8(player + 0x102, c.u8(player + 0x102) - 1u);

    // The drift joins the condition, then decays (or is reset to the pool's value once it reaches its floor).
    const double drift = c.f32(player + 0x5c), floor = c.f32(singles + 0x34);
    c.put_f32(player + 0x50, float(fp.fadds(c.f32(player + 0x50), drift)));
    if (floor == double(c.f32(player + 0x5c))) c.put32(player + 0x5c, c.u32(singles));
    else c.put_f32(player + 0x5c, float(fp.frsp(fp.fmul(c.f32(player + 0x5c), c.f64(doubles + 0x28)))));
    // A load above 50 costs condition: pow((load - 50), pool) scaled, capped.
    if (const auto load = c.u8(player + 1); load > 50) {
        const auto low = (load - 50) ^ 0x80000000u;
        c.put32(frame.at(0x38), 0x43300000); c.put32(frame.at(0x3c), low);
        c.set_f(1, fp.fsub(std::bit_cast<double>(UINT64_C(0x4330000000000000) | low), c.f64(doubles + 0x80)));
        c.set_f(2, c.f64(doubles + 0x168));
        leave(c, {{3, load}, {4, raw_stamina}, {5, std::uint32_t(exertion)}});
        c.call(0x10780fc0, 0x10239510);
        c.set(2, c.u32(frame.at(0x14)));
        auto cost = fp.fmuls(c.f32(singles + 0x70), fp.frsp(c.f(1)));
        if (cost > c.f64(doubles + 0x2d8)) cost = c.f32(singles + 0xb4);
        c.put_f32(player + 0x50, float(fp.fsubs(c.f32(player + 0x50), cost)));
    }
    // Clamped to the pool's range.
    const auto lowest = c.f64(doubles + 0x10);
    double condition;
    if (lowest > double(c.f32(player + 0x50))) condition = lowest;
    else {
        const auto highest = c.f64(doubles + 0x2e0);
        condition = highest < double(c.f32(player + 0x50)) ? highest : double(c.f32(player + 0x50));
    }
    c.put_f32(player + 0x50, float(fp.frsp(condition)));
}

void consume_condition(Cpu& c, std::uint32_t player, std::int16_t action, double work) {
    const auto doubles = c.u32(c.r(2) - 0x51e8);
    const auto singles = c.u32(c.r(2) - 0x51e0);
    c.set(7, doubles); compare(c, action, -1); c.set(6, singles);
    Fpu fp(c);
    if (action == -1) {
        unsigned factor = 0xcc;
        for (const auto [threshold, coefficient] : {std::pair{0xb8u, 0x64u},
                 std::pair{0xc0u, 0x5cu}, std::pair{0xc4u, 0xc8u}}) {
            c.set_f(2, c.f32(player + 0x50));
            fp.fcmp(0, c.f(2), c.f32(singles + threshold));
            if (c.cr(0) & 4) { factor = coefficient; break; }
        }
        c.set_f(2, c.f32(singles + factor));
        c.set_f(1, fp.fmuls(c.f(2), work));
        c.set_f(2, c.f32(player + 0x50));
        const auto cost = fp.fdivs(c.f(1), c.f32(singles + 0xbc));
        const auto condition = fp.fsubs(c.f(2), cost);
        c.put_f32(player + 0x50, float(condition));
        c.set_f(1, c.f32(player + 0x50)); fp.fcmp(0, c.f(1), c.f32(singles));
        // bgelr is !LT, including an unordered comparison.
        if (c.cr(0) & 8) c.put32(player + 0x50, c.u32(singles));
        return;
    }

    c.set(4, std::uint32_t(std::int32_t(action)));
    const auto index = std::uint32_t(std::int32_t(action)) - 19;
    auto destination = 0x10239738u;
    if (compare_logical(c, index, 27) <= 0) {
        destination = c.u32(c.u32(c.r(2) - 0x5200) + index * 4);
        c.set(4, destination); c.s.wr<4>(reg::ctr, destination);
    }
    // The pinned original table has exactly these three formula targets.
    // A foreign destination keeps the original tail-transfer contract.
    if (destination != 0x10239690 && destination != 0x102396e4 && destination != 0x10239738) {
        c.s.pc = destination; run_until(c.s, c.lr()); return;
    }
    const auto factor = destination == 0x10239690 ? 0x28u : destination == 0x102396e4 ? 0x170u : 0x2f8u;
    const auto fused_site = destination + 0x10;
    const auto resistance = c.f32(player + 0xd8);
    auto cost = fp.multiply_add(fused_site, c.f64(doubles + 0x2e8), resistance, c.f64(doubles + 0x38));
    c.set_f(3, c.f64(doubles + factor)); c.set_f(4, c.f64(doubles + 0x1f0));
    c.set_f(5, c.f32(player + 0x50));
    cost = fp.fmul(c.f(3), cost); cost = fp.fmul(c.f(4), cost); c.set_f(2, cost);
    c.set_f(1, fp.frsp(fp.fdiv(cost, c.f64(doubles + 0x2f0))));
    c.set_f(1, fp.fsubs(c.f(5), c.f(1))); c.put_f32(player + 0x50, float(c.f(1)));
    c.set_f(1, c.f32(player + 0x50)); fp.fcmp(0, c.f(1), c.f32(singles));
    if (c.cr(0) & 8) c.put32(player + 0x50, c.u32(singles));
}
}

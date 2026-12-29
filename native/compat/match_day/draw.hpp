#pragma once
#include "day.hpp"
#include "engine/random/draw.hpp"
#include "native_fp.hpp"

namespace cm::aot::match_day {
namespace random = cm::engine::random;
struct Drawing : DayCall {
    using DayCall::DayCall;
    template <unsigned Cursor> void loadPool() {
        constant(Cursor - 3, -0x7b90);
        constant(Cursor - 2, -0x7b8c);
        constant(Cursor - 1, -0x7b88);
        constant(Cursor, -0x7b84);
    }
    template <unsigned Cursor> Word sample() {
        const Word p = c.u32(c.r(Cursor)), salt = c.u32(c.r(Cursor - 3));
        return c.u16(p) + salt;
    }
    template <unsigned Cursor> Word draw(Word site, Int limit) {
        advance<Cursor>(site + 4);
        return random::bounded(sample<Cursor>(), limit);
    }
    double biased(Word at, Word value) {
        c.put32(local(at + 4), value ^ 0x80000000);
        c.put32(local(at), 0x43300000);
        return c.f64(local(at));
    }
    Word truncate(Word at, double value) {
        c.put64(local(at), native_fp::Arithmetic(c).fctiwz(0, value));
        return c.u32(local(at + 4));
    }
};

inline void drawBounded(State& s, Port* port) {
    Drawing f(s, 0x101cf8b0, port);
    auto& c = f.c;
    f.save<20>();
    const Int limit = Int(f.bind(30, c.r(3)));
    f.loadPool<28>();
    const Word constants = f.constant(29, -0x52fc);
    f.push(0x80);
    f.record(Word(limit));
    if (!limit) return f.finish<20>(0x80, 0);
    f.advance<28>(0x101cf904);
    if (!random::scaled(limit)) {
        f.signedValue(limit);
        return f.finish<20>(0x80, random::bounded(f.sample<28>(), limit));
    }
    // Multiplication wraps to 32 bits before division by 65535. The
    // correction therefore never exceeds 32768, even at INT_MIN.
    c.set(9, 0x43300000);
    const auto bound = f.biased(72, limit);
    const Word cursor = f.bind(3, c.u32(c.r(28)));
    const auto bias = c.f64(constants + 72);
    const auto scale = (bound - bias) / c.f64(constants + 80);
    const auto value = f.bind(8, c.u16(cursor));
    const Word sum = f.bind(7, value + c.u32(c.r(25)));
    const Int residue = random::residue(sum);
    c.set({{4, Int(Word(limit) * 10) < 0 ? 1u : 0u}, {5, sum - residue}, {6, Int(sum) < 0 ? 1u : 0u}});
    const Int correction = Int(f.bind(22, random::correction_limit(limit)));
    const Word base = f.bind(31, f.truncate(56, scale * (f.biased(64, residue) - bias)));
    Int extra = 0;
    if (correction) {
        f.advance<28>(0x101cf9f0, true);
        extra = random::bounded(f.sample<28>(), correction);
    }
    const Int raw = Int(base + Word(Int(Word(extra) + 5) / 10));
    f.signedValue(raw, Int(Word(limit) - 1));
    c.set(4, Int(Word(extra) + 5) < 0);
    f.finish<20>(0x80, random::corrected(limit, base, extra));
}
} // namespace cm::aot::match_day

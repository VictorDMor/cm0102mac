#pragma once
#include "pool_call.hpp"
#include "engine/random/draw.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::compat {
// The setup code keeps the same four pool slots one register earlier
// and reads the two coefficients in the opposite order.
struct DrawLayout {
    unsigned cursor = 29, constants = 25, divisor = 0, bias = 8;
};
template<std::uint32_t Entry, DrawLayout Layout = DrawLayout{}> class PooledDraw {
    PoolCall& call;
    guest::Cpu& c;

    std::int32_t sample(std::int32_t limit) {
        c.set(3, c.u32(c.r(Layout.cursor)));
        c.compare(0, limit, 0);
        c.set(0, c.u32(c.r(Layout.cursor - 3)));
        const auto sum = c.u16(c.r(3)) + c.r(0);
        c.set(3, sum);
        return engine::random::bounded(sum, limit);
    }

    // Retain the quotient's sign and carry at refill and return. These
    // belong to the ABI. The draw itself uses the signed domain rules.
    std::int32_t scaled(std::int32_t limit) {
        guest::Fpu fp(c);
        // The two signed conversions use the same live bias. Preserve
        // both stack temporaries and the original order of the pool reads.
        c.set(9, 0x43300000);
        c.set(0, std::uint32_t(limit) ^ 0x80000000);
        c.put32(c.sp() + 0x4c, c.r(0));
        c.set(5, 0x80010000);
        c.set(3, c.u32(c.r(Layout.cursor)));
        c.set(4, 0x10000);
        c.put32(c.sp() + 0x48, c.r(9));
        c.set(6, 0x80008001);
        c.set_f(2, c.f64(c.r(Layout.constants) + Layout.bias));
        const auto tenfold = std::uint32_t(limit) * 10;
        c.set(0, tenfold);
        c.set_f(1, c.f64(c.sp() + 0x48));
        c.set(5, 65535);
        c.set_f(0, c.f64(c.r(Layout.constants) + Layout.divisor));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set(4, call.high(c.r(6), tenfold));
        c.set(8, c.u16(c.r(3)));
        c.set(7, c.u32(c.r(Layout.cursor - 3)));
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        c.put32(c.sp() + 0x40, c.r(9));
        const auto sum = c.r(8) + c.r(7);
        const auto value = engine::random::residue(sum);
        const auto correction = engine::random::correction_limit(limit);
        c.set(7, sum);
        c.set(6, sum >> 31);
        c.set(5, sum - std::uint32_t(value));
        call.carry(tenfold + c.r(4), 15);
        c.set(4, tenfold >> 31);
        c.set(22, std::uint32_t(correction));
        call.record(c.r(22));
        c.set(0, std::uint32_t(value) ^ 0x80000000);
        c.put32(c.sp() + 0x44, c.r(0));
        c.set_f(0, fp.fsub(c.f64(c.sp() + 0x40), c.f(2)));
        c.put64(c.sp() + 0x38, fp.fctiwz(0, fp.fmul(c.f(1), c.f(0))));
        c.set(31, c.u32(c.sp() + 0x3c));

        // The wrapped tenfold word divided by 65535 has magnitude <=
        // 32768. A second scaled sample cannot arise at a real entry.
        std::int32_t extra = 0;
        if (correction) {
            call.advance<Layout.cursor>(Entry + 0x140, true);
            c.compare(0, correction, -65535);
            c.set({{3, 0xffff0000}, {0, 0xffff0001}});
            extra = sample(correction);
        }
        const auto rounded = std::uint32_t(extra) + 5;
        call.carry(call.high(0x66666667, rounded), 2);
        c.set(4, rounded >> 31);
        const auto corrected = std::int32_t(c.r(31) + std::uint32_t(std::int32_t(rounded) / 10));
        c.compare(0, corrected, std::int32_t(std::uint32_t(limit) - 1));
        return engine::random::corrected(limit, c.r(31), extra);
    }

public:
    explicit PooledDraw(PoolCall& call) : call(call), c(call.cpu) {}
    std::int32_t run() {
        const auto limit = std::int32_t(c.r(30));
        if (!limit) return 0;
        call.advance<Layout.cursor>(Entry + 0x54);
        // The first conversion store can fault before r3 is overwritten.
        // Its value then identifies which threshold was compared last.
        const bool above = limit > 65535;
        c.set(3, above ? 0x10000 : 0xffff0000);
        c.compare(0, limit, above ? 65535 : -65535);
        if (engine::random::scaled(limit)) return scaled(limit);
        c.set(0, 0xffff0001);
        return sample(limit);
    }
};
// Match events and training select different constant pools and
// return addresses for the same pair of refill calls.
template<std::uint32_t Entry, int Coefficients>
inline void pooled_draw(State& s, SemanticDependencyDispatch* dependencies) {
    PoolCall call(s, Entry, dependencies);
    auto& c = call.cpu;
    call.save<20>();
    c.set(30, c.r(3));
    call.record(c.r(30));
    c.set(25, c.toc(Coefficients));
    c.set(26, c.toc(-0x7b90));
    c.set(27, c.toc(-0x7b8c));
    c.set(28, c.toc(-0x7b88));
    c.set(29, c.toc(-0x7b84));
    call.push(0x80);
    call.finish<20>(0x80, std::uint32_t(PooledDraw<Entry>(call).run()));
}
} // namespace cm::aot::compat

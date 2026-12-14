#pragma once

#include "../../engine/match/condition.hpp"
#include "../../guest_abi.hpp"
#include <array>

namespace cm::aot::condition {

// The no-action branch of 0x10239590, shared with the side calculation.
// The full entry leaves the working FPRs and comparison status live. Its
// native-first caller needs only the condition and the ordered memory effects.
template<bool Publish>
inline void consume_work(guest::Cpu& c, auto& fp, std::uint32_t player, std::uint32_t singles, double work) {
    constexpr std::array<unsigned, 3> thresholds{0xb8, 0xc0, 0xc4};
    constexpr std::array<unsigned, 4> factors{0x64, 0x5c, 0xc8, 0xcc};
    const auto at = player + 0x50;
    const auto band = engine::match::work_cost([&](engine::match::ConditionLimit level) {
        const double current = c.f32(at);
        if constexpr (Publish) c.set_f(2, current);
        const double limit = c.f32(singles + thresholds[unsigned(level)]);
        if constexpr (Publish) {
            c.set_f(0, limit);
            fp.fcmp(0, c.f(2), limit);
            return (c.cr(0) & 4) != 0;
        }
        return current > limit;
    });
    const double factor = c.f32(singles + factors[unsigned(band)]);
    if constexpr (Publish) c.set_f(2, factor);
    // The original loads the divisor before its final condition read.
    // A read callback may change the condition or an earlier operand.
    const double divisor = c.f32(singles + 0xbc);
    if constexpr (Publish) c.set_f(0, divisor);
    const auto scaled = fp.fmuls(Publish ? c.f(2) : factor, Publish ? c.f(1) : work);
    if constexpr (Publish) c.set_f(1, scaled);
    const double before = c.f32(at);
    if constexpr (Publish) c.set_f(2, before);
    const auto cost = fp.fdivs(Publish ? c.f(1) : scaled, Publish ? c.f(0) : divisor);
    const auto result = fp.fsubs(before, cost);
    if constexpr (Publish) c.set_f(0, result);
    c.put_f32(at, float(result));
    const double after = c.f32(at);
    if constexpr (Publish) c.set_f(1, after);
    const double floor = c.f32(singles);
    if constexpr (Publish) {
        c.set_f(0, floor);
        fp.fcmp(0, c.f(1), floor);
    }
    // Unordered comparisons leave the stored value alone.
    if (Publish ? (c.cr(0) & 8) != 0 : after < floor) {
        const double minimum = c.f32(singles);
        if constexpr (Publish) c.set_f(0, minimum);
        c.put_f32(at, float(minimum));
    }
}

}  // namespace cm::aot::condition

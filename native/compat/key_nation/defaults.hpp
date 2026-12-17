#pragma once
#include "call.hpp"
namespace cm::aot::key_nation {
namespace preferred {
// The configured nation and its region take precedence. When either is
// absent, select the first row whose nation has a playable league.
template <bool Region> void select(State& s, Word entry, SemanticDependencyDispatch* services) {
    Call call(s, entry, services);
    auto& c = call.cpu;
    c.set(3, c.toc(-0x64c4));
    c.set(4, c.toc(slot::table));
    c.set(3, c.u32(c.r(3)));
    if (call.nonnull(3)) {
        if constexpr (!Region) return c.finish();
        c.set(3, c.u32(c.r(3) + Nation::region));
        if (call.nonnull(3)) return c.finish();
    }
    constexpr auto index = Region ? 5 : 6, offset = Region ? 3 : 5, value = Region ? 6 : 3;
    c.set({{0, rules::count / 2}, {index, 0}, {offset, 0}});
    s.wr<4>(guest::reg::ctr, c.r(0));
    const auto match = [&](Word delta) {
        c.set(value, c.u32(c.r(4) + delta));
        if (!call.nonnull(value)) return false;
        c.set(0, c.u8(c.r(value) + Nation::active));
        c.set(0, c.r(0) & 2);
        call.record(c.r(0));
        return c.r(0) != 0;
    };
    do {
        s.step(Region ? 0x10192280 : 0x10192308);
        if (match(0) || match(Calendar::bytes)) {
            if constexpr (Region) c.set(3, c.u32(c.r(6) + Nation::region));
            return c.finish();
        }
        c.set({{offset, c.r(offset) + Calendar::bytes}, {4, c.r(4) + 2 * Calendar::bytes}, {index, c.r(index) + 1}});
    } while (call.counted());
    c.set(3, 0);
    c.finish();
}
} // namespace preferred
inline void default_region(State& s, SemanticDependencyDispatch* services) {
    preferred::select<true>(s, 0x10192250, services);
}
inline void default_nation(State& s, SemanticDependencyDispatch* services) {
    preferred::select<false>(s, 0x101922e0, services);
}

// Rows with no country represent the regional calendars. They receive
// a serial number even when the country-specific calendars are disabled.
inline void number_calendars(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191c40, services);
    auto& c = call.cpu;
    c.set(5, c.toc(-0x73f0));
    c.set({{6, 0}, {0, rules::count / 2}});
    c.set(4, c.toc(slot::table));
    c.put8(c.r(5), c.r(6));
    c.set(8, 0);
    s.wr<4>(guest::reg::ctr, c.r(0));
    auto number = [&]() {
        c.set(7, c.r(4) + c.r(6));
        c.set(3, c.u32(c.r(7)));
        if (call.nonnull(3)) {
            c.set(0, c.u8(c.r(3) + Nation::active));
            if (!call.byte(0)) return;
        }
        c.set(3, c.u8(c.r(5)));
        c.set(0, c.r(3) + 1);
        c.put8(c.r(7) + 0x14, c.r(3));
        c.put8(c.r(5), c.r(0));
    };
    do {
        s.step(0x10191c60);
        number();
        c.set(6, c.r(6) + Calendar::bytes);
        number();
        c.set(6, c.r(6) + Calendar::bytes);
        c.set(8, c.r(8) + 1);
    } while (call.counted());
    c.set(3, 1);
    c.finish();
}
} // namespace cm::aot::key_nation

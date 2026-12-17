#pragma once
#include "search.hpp"
namespace cm::aot::key_nation {
// A zero key can match a vacant row. The missing-nation answer differs
// from the missing-region fallback used by the club and competition paths.
inline bool find_nation(Call& call, unsigned address, unsigned index, unsigned needle, Word loop) {
    auto& c = call.cpu;
    if (const auto result = scan(c.s, c.r(address), c.r(needle), loop)) {
        c.set(index, result->row);
        c.set(address, c.r(address) + result->row * Calendar::bytes);
        // Either the key matched, or the final row-count comparison did.
        c.set(0, result->found() ? result->last : Word(rules::count));
        c.compare_logical(0, c.r(0), c.r(0));
        return result->found();
    }
    c.set(index, 0);
    while (call.more(index)) {
        c.s.step(loop);
        c.set(0, c.u32(c.r(address)));
        if (call.equal(0, needle)) return true;
        c.set(address, c.r(address) + Calendar::bytes);
        c.set(index, c.r(index) + 1);
    }
    return false;
}
inline void nation_index(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191f80, services);
    auto& c = call.cpu;
    c.set(4, c.toc(slot::table));
    c.set(3, find_nation(call, 4, 5, 3, 0x10191f90) ? c.r(5) : rules::unknown_nation);
    c.finish();
}
inline void active_region(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101926b0, services);
    auto& c = call.cpu;
    static_assert(rules::count % 2 == 0);
    c.set(0, rules::count / 2);
    c.set(4, c.toc(slot::table));
    c.set({{7, 0}, {5, 0}});
    s.wr<4>(guest::reg::ctr, c.r(0));
    const auto active = [&](Word offset) {
        c.set(6, c.u32(c.r(4) + offset));
        if (!call.nonnull(6)) return false;
        c.set(0, c.u32(c.r(6) + Nation::region));
        if (!call.equal(0, 3)) return false;
        c.set(0, c.u8(c.r(6) + Nation::active));
        return call.byte(0);
    };
    do {
        s.step(0x101926c8);
        if (active(0) || active(Calendar::bytes)) {
            c.set(3, 1);
            return c.finish();
        }
        c.set({{5, c.r(5) + Calendar::bytes}, {4, c.r(4) + 2 * Calendar::bytes}, {7, c.r(7) + 1}});
    } while (call.counted());
    c.set(3, 0);
    c.finish();
}
inline void count_nations(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10193550, services);
    auto& c = call.cpu;
    c.set(4, c.toc(slot::table));
    c.set({{7, 0}, {6, 0}});
    auto include = [&] {
        c.set(5, c.u32(c.r(4)));
        if (!call.nonnull(5)) return false;
        c.set(5, c.u8(c.r(5) + Nation::active));
        if (!call.byte(5)) return false;
        c.set(0, c.u8(c.r(3) + 8));
        const bool restrict = call.byte(0);
        if (restrict) {
            c.set(0, c.r(5) & 2);
            call.record(c.r(0));
        }
        return rules::eligible(c.r(5), restrict);
    };
    while (call.more(6)) {
        c.s.step(0x10193560);
        if (include()) c.set(7, c.r(7) + 1);
        c.set({{4, c.r(4) + Calendar::bytes}, {6, c.r(6) + 1}});
    }
    c.set(3, c.r(7));
    c.finish();
}
} // namespace cm::aot::key_nation

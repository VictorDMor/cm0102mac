#pragma once
#include "lookup.hpp"
namespace cm::aot::key_nation {
inline void club_index(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191fd0, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::text));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.spill(29);
    c.set(29, c.toc(slot::table));
    call.spill(28);
    c.set(28, c.r(3));
    call.push(0x70);
    const auto direct = [&] {
        if (call.outside(0x10192000)) return false;
        c.set(4, c.u32(c.r(28) + Club::nation));
        if (!call.nonnull(4)) return false;
        c.set(0, c.u8(c.r(4) + Nation::active));
        return call.byte(0);
    };
    if (direct()) {
        if (!find_nation(call, 29, 3, 4, 0x1019202c)) {
            call.alert(c.r(31), c.r(30), {0x262, 0x40, 0x38, 0x10192068});
            call.fail();
        }
        return call.restore<28>(0x70);
    }
    // The range gate is called twice on the fallback path. It can change
    // both the result and the club's nation while the comparison is live.
    c.set(3, c.r(28));
    if (call.outside(0x101920b4)) return call.restore<28>(0x70, rules::international);
    c.set({{3, 0}, {5, 0}});
    while (call.more(3)) {
        s.step(0x101920c8);
        c.set(6, c.u32(c.r(28) + Club::nation));
        if (call.nonnull(6)) {
            c.set(4, c.r(5) + Calendar::region);
            c.set(0, c.u32(c.r(6) + Nation::region));
            c.set(4, c.u32(c.r(29) + c.r(4)));
            if (call.equal(4, 0)) return call.restore<28>(0x70);
        }
        c.set({{5, c.r(5) + Calendar::bytes}, {3, c.r(3) + 1}});
    }
    call.restore<28>(0x70, rules::default_region);
}

struct Competition {
    static constexpr Word region = 4, nation = 8;
};
// Empty nation fields select a regional competition. Some tournaments
// have a dedicated index even when another region would otherwise match.
inline void competition_index(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10192130, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::table));
    call.spill(30);
    c.set(30, c.r(3));
    call.push(0x40);
    c.set(4, c.u32(c.r(3) + Competition::nation));
    if (call.nonnull(4)) {
        if (!find_nation(call, 31, 3, 4, 0x10192160)) c.set(3, rules::unknown_nation);
        return call.restore<30>(0x40);
    }
    call.manager(0x10192740, 0x10192190);
    if (call.byte(3)) return call.restore<30>(0x40, 0);
    c.set(3, c.r(30));
    call.manager(0x10192860, 0x101921a8);
    if (call.byte(3)) return call.restore<30>(0x40, 1);
    c.set(3, c.toc(-0x68bc));
    c.set(4, c.u32(c.r(30)));
    c.set(0, c.u32(c.r(3)));
    c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
    if (!(c.cr(0) & 2)) {
        c.set(3, c.toc(-0x6960));
        c.set(0, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
    }
    if (c.cr(0) & 2) return call.restore<30>(0x40, 2);
    c.set({{3, 0}, {4, 0}});
    while (call.more(3)) {
        s.step(0x101921f0);
        c.set(5, c.r(31) + c.r(4));
        c.set(0, c.u32(c.r(5)));
        if (!call.nonnull(0)) {
            c.set(6, c.u32(c.r(30) + Competition::region));
            if (call.nonnull(6)) {
                c.set(0, c.u32(c.r(5) + Calendar::region));
                if (call.equal(6, 0)) return call.restore<30>(0x40);
            }
        }
        c.set({{4, c.r(4) + Calendar::bytes}, {3, c.r(3) + 1}});
    }
    call.restore<30>(0x40, rules::default_region);
}
} // namespace cm::aot::key_nation

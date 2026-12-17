#pragma once
#include "call.hpp"
#include "engine/key_nation/initial.hpp"
#include "localization_format_adapter.hpp"
namespace cm::aot::key_nation {
namespace selection {
struct Groups {
    static constexpr Word pivot = 0, order = 4, league_only = 8, size = 9, alternate = 10;
};
struct Partition {
    Call& call;
    guest::Cpu& c;
    bool next() {
        c.set(3, c.u32(c.r(29) + Groups::order));
        c.set(0, Word(std::int8_t(c.r(6))));
        c.set(0, c.u8(c.r(3) + c.r(0)));
        c.set(0, Word(std::int8_t(c.r(0))) * Calendar::bytes);
        c.set(5, c.u32(c.r(31) + c.r(0)));
        if (!call.nonnull(5)) return false;
        c.set(3, c.u8(c.r(5) + Nation::active));
        if (!call.byte(3)) return false;
        c.set(0, c.u8(c.r(29) + Groups::league_only));
        const bool league = call.byte(0);
        if (league) {
            c.set(0, c.r(3) & 2);
            call.record(c.r(0));
        }
        return rules::eligible(c.r(3), league);
    }
    void consider() {
        c.set(0, c.u8(c.r(29) + Groups::size));
        c.set(30, c.r(30) + 1);
        c.set(4, Word(std::int8_t(c.r(30))));
        const auto n = std::int8_t(c.r(0));
        c.set(3, Word(int(n) + 1));
        call.carry(c.r(3) + (c.r(3) >> 31), 1);
        c.set(0, Word(rules::pivot_rank(n)));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        if (c.cr(0) & 2) {
            c.set(0, c.u8(c.r(29) + Groups::alternate));
            const bool alternate = call.byte(0);
            c.set(0, c.u8(c.r(5) + Nation::field(alternate)));
            c.put8(c.r(29) + Groups::pivot, c.r(0));
        }
    }
};
// The compiler compares signed bytes with a half difference. Preserve
// the carry of the shift and the residual word along with the answer.
inline void comparison(Call& call, Word group) {
    auto& c = call.cpu;
    const auto delta = c.r(4) ^ c.r(0);
    call.carry(delta, 1);
    c.set(0, Word(std::int32_t(delta) >> 1) - (delta & c.r(4)));
    c.set(3, group);
    c.finish();
}
} // namespace selection

inline void group_by_initial(State& s, SemanticDependencyDispatch* services) {
    using selection::Groups;
    Call call(s, 0x101932f0, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::table));
    call.spill(30);
    c.set(30, 0);
    call.spill(29);
    c.set(29, c.r(3));
    call.save_link();
    c.set(0, 0);
    call.allocate_frame(0x50);
    c.put8(c.r(3) + Groups::league_only, c.r(4));
    c.put32(c.r(3) + Groups::order, c.r(5));
    c.put8(c.r(3) + Groups::pivot, c.r(0));
    c.put8(c.r(3) + Groups::alternate, c.r(6));
    call.manager(0x10193550, 0x1019332c);
    c.put8(c.r(29) + Groups::size, c.r(3));
    c.set(6, 0);
    selection::Partition groups{call, c};
    // Later reads remain observable, even after finding a pivot.
    while (call.more(6)) {
        s.step(0x10193338);
        if (groups.next()) groups.consider();
        c.set(6, c.r(6) + 1);
    }
    call.restore<29>(0x50, c.r(29));
}
inline void group_count(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101933f0, services);
    auto& c = call.cpu;
    auto n = c.i8(c.r(3) + selection::Groups::size);
    c.set({{4, Word(n)}, {0, rules::single_group_limit}});
    selection::comparison(call, rules::group_count(n));
}
inline void initial_group(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101934f0, services);
    auto& c = call.cpu;
    c.set(0, c.u8(c.r(3) + selection::Groups::alternate));
    const bool alternate = call.byte(0);
    c.set(4, c.u8(c.r(4) + Nation::field(alternate)));
    c.set(0, c.u8(c.r(3) + selection::Groups::pivot));
    const auto first = std::int8_t(c.r(4)), pivot = std::int8_t(c.r(0));
    c.set({{4, Word(first)}, {0, Word(pivot)}});
    selection::comparison(call, rules::initial_group(first, pivot));
}
inline void initial_label(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10193420, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.compare(0, std::int32_t(c.r(5)), 20);
    c.set(31, c.toc(slot::text));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.push(0x70);
    if (c.cr(0) & 8) {
        call.alert(c.r(31), c.r(30), {0x574, 0x40, 0x38, 0x1019345c});
        c.set(3, c.toc(slot::running));
        c.set(0, 0);
        c.put8(c.r(3), c.r(0));
    } else {
        const bool second = call.byte(6);
        const auto pivot = c.u8(c.r(3) + selection::Groups::pivot);
        if (second) c.set(0, pivot);
        c.set({{3, c.r(4)},
               {4, c.r(31) + (second ? 0xc4u : 0xa9u)},
               {5, Word(rules::label_initial(std::int8_t(pivot), second))}});
        call.owned<try_modern_localization_format>(0x10727890, second ? 0x101934d4 : 0x101934b8);
    }
    call.restore<30>(0x70);
}
} // namespace cm::aot::key_nation

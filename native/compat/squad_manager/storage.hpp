#pragma once
#include "call.hpp"
#include "compat/runtime/required_file.hpp"

namespace cm::aot::squad_manager {
inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104aca50, services);
    auto& c = call.cpu;
    call.save<25>();
    c.set(29, c.toc(slot::text));
    c.set(26, c.r(3));
    c.set(30, c.toc(slot::second_name));
    c.set(27, c.r(4));
    c.set(31, c.toc(slot::first_name));
    call.push(0x360);
    while (!compat::required_file<25>(call, 0x104acb1c)) s.step(0x104aca74);
    c.set(0, 0);
    c.compare_logical(0, c.r(27), 0);
    c.put16(c.r(26), c.r(0));
    if (!(c.cr(0) & 2)) {
        c.set({{3, c.r(26)}, {4, c.r(27)}});
        call.manager(0x104acba0, 0x104acb80);
    }
    call.finish<25>(0x360, c.r(26));
}

// The member contains a single zero-extended word. Old high bits are
// ignored on load. Open and transfer failures both leave the member
// alone after reporting the error, even if open succeeded.
template <bool Write> void transfer_year(State& s, SemanticDependencyDispatch* services) {
    constexpr Word open_back = Write ? 0x104acd34 : 0x104acbe4;
    constexpr Word frame = 0xa0;
    constexpr unsigned first = Write ? 29 : 28;
    Call call(s, Write ? 0x104accf0 : 0x104acba0, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::text));
    c.set(5, Write);
    call.spill(30);
    c.set(6, 0x16);
    c.set(30, c.toc(slot::message));
    c.set(7, 4);
    call.spill(29);
    c.set(29, c.toc(slot::running));
    if constexpr (Write) {
        call.push(frame);
        c.set(0, c.u16(c.r(3)));
        c.set({{3, c.r(4)}, {4, c.r(31) + 0x37}});
        c.put32(c.sp() + 0x38, c.r(0));
    } else {
        call.spill(28);
        c.set({{28, c.r(3)}, {3, c.r(4)}, {4, c.r(31) + 0x37}});
        call.push(frame);
    }
    const auto failed = [&](compat::AlertSite site) {
        call.alert(c.r(31), c.r(30), site);
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(29), c.r(0));
        call.restore<first>(frame);
    };
    call.archive(0x107475b0, open_back);
    c.compare_logical(0, c.r(3), 0);
    c.put32(c.sp() + 0x3c, c.r(3));
    if (c.cr(0) & 2) return failed({Write ? 0x68u : 0x43u, 0x70, 0x48, open_back + 0x24});
    c.set({{6, c.r(3)}, {3, c.sp() + 0x38}, {4, 4}, {5, 1}});
    call.archive(Write ? 0x10747cc0 : 0x10747a80, open_back + 0x78);
    c.compare(0, std::int32_t(c.r(3)), 1);
    if (c.r(3) != 1) return failed({Write ? 0x6fu : 0x4au, 0x50, 0x40, open_back + 0x98});
    if constexpr (!Write) {
        c.set(0, c.u32(c.sp() + 0x38));
    }
    c.set(3, c.sp() + 0x3c);
    if constexpr (!Write) c.put16(c.r(28), c.r(0));
    call.archive(0x10747900, Write ? 0x104ace14 : 0x104acccc);
    call.restore<first>(frame, 1);
}
inline void read_year(State& s, SemanticDependencyDispatch* services) {
    transfer_year<false>(s, services);
}
inline void write_year(State& s, SemanticDependencyDispatch* services) {
    transfer_year<true>(s, services);
}
} // namespace cm::aot::squad_manager

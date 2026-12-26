#pragma once
#include "call.hpp"

namespace cm::aot::officials_manager {
inline void destroy(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::destroy, dispatch);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, c.r(3));
    call.record(c.r(30));
    call.push(0x40);
    if (!(c.cr(0) & 2)) {
        const auto discard = [&](auto field, Word back) {
            const auto address = [&] { return (Manager{c.r(30)}.*field)(); };
            c.set(3, c.u32(address()));
            if (call.present(c.r(3))) {
                call.heap<0x10775170>(back);
                c.set(0, 0);
                c.put32(address(), 0);
            }
        };
        discard(&Manager::duties, 0x102d0df0);
        discard(&Manager::groups, 0x102d0e08);
        discard(&Manager::grades, 0x102d0e20);
        const auto deletion = std::int16_t(c.r(31));
        c.set(0, deletion);
        call.record(deletion);
        if (deletion > 0) {
            c.set(3, c.r(30));
            call.release(0x102d0e38);
        }
    }
    call.restore<30>(0x40, c.r(30));
}
} // namespace cm::aot::officials_manager

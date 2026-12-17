#pragma once
#include "call.hpp"
#include "localization_format_adapter.hpp"
#include <array>

namespace cm::aot::key_nation {
// Availability and the optional label are queried by the league picker.
// Its play-only policy for England is applied separately by the caller.
inline void lower_divisions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10192d60, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, c.r(3), 0);
    c.set(31, c.toc(slot::text));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.push(0x70);
    if (c.cr(0) & 2) return call.restore<30>(0x70, 0);
    if (call.nonnull(4)) {
        c.compare(0, std::int32_t(c.r(5)), 20);
        if (c.cr(0) & 8) {
            call.alert(c.r(31), c.r(30), {0x496, 0x40, 0x38, 0x10192db4});
            call.fail();
            return call.restore<30>(0x70);
        }
    }
    struct Option {
        int nation_id;
        Word format, back;
    };
    constexpr std::array options{Option{-0x7a10, 0x2b, 0x10192e24}, Option{-0x7af4, 0x63, 0x10192e50},
                                 Option{-0x7a14, 0x76, 0x10192e7c}, Option{-0x79fc, 0x87, 0x10192ea8},
                                 Option{-0x7a18, 0x87, 0x10192ed4}, Option{-0x7514, 0x99, 0x10192f00}};
    for (const auto& option : options) {
        const bool england = option.nation_id == options.front().nation_id;
        const unsigned id = england ? 5 : 3;
        c.set(id, c.toc(option.nation_id));
        if (england) c.set(6, c.u32(c.r(3) + Nation::id));
        c.set(0, c.u32(c.r(id)));
        c.compare(0, std::int32_t(c.r(6)), std::int32_t(c.r(0)));
        if (!(c.cr(0) & 2)) continue;
        if (call.nonnull(4)) {
            c.set({{3, c.r(4)}, {4, c.r(31) + option.format}});
            if (england) c.set(5, c.r(31) + 0x62);
            call.owned<try_modern_localization_format>(0x10727890, option.back);
        }
        return call.restore<30>(0x70, 1);
    }
    call.restore<30>(0x70, 0);
}
} // namespace cm::aot::key_nation

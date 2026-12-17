#pragma once
#include "key_nation_adapter.hpp"
#include "compat/runtime/scoped_owner.hpp"
#include "guest_abi.hpp"
#include "routine_check.hpp"

namespace cm::aot::key_nation {
struct ClubAddress {
    std::uint32_t value;
};

// The database only asks about membership in the window. Keep the call
// itself, including both null outputs, so the legacy stack and callbacks
// remain visible even though no dates are returned.
inline std::uint32_t active_window(guest::Cpu& c, ClubAddress club, std::uint32_t back) {
    constexpr std::uint32_t entry = 0x101929b0;
    static_assert(Index::find(entry) != Index::missing);
    c.set({{3, club.value}, {4, 0}, {5, 0}});
    if (dispatch_probe || routine_checker) {
        c.call(entry, back);
    } else {
        const auto stack = c.sp();
        c.link(back);
        c.s.pc = entry;
        compat::run_scoped_owner(c.s, back, try_modern_key_nation);
        if (c.sp() != stack) throw std::logic_error("Calendar call returned on a different stack");
    }
    return c.r(3);
}
} // namespace cm::aot::key_nation

#pragma once
#include "guest_abi.hpp"
#include "match_attendance_adapter.hpp"

namespace cm::aot::match_attendance {
// A null output pointer asks only for the attendance. Otherwise the game
// also receives the two allocations before the final random adjustment.
struct Request {
    std::uint32_t fixture, output;
    void run(guest::Cpu& c, std::uint32_t back) const {
        c.set({{3, c.u32(c.toc(-0x742c))}, {4, fixture}, {5, output}});
        c.call_in_place(entries.front(), back);
    }
};
} // namespace cm::aot::match_attendance

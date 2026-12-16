#pragma once
#include "coach_grid.hpp"

namespace cm::aot::training {

inline void refresh_coaches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d2b30, services);
    auto& c = call.cpu;
    const Club club{c.r(4)};
    const Manager training{c.r(3)};
    const auto supplied = c.r(5);
    call.save<19>();
    c.set(8, c.toc(slot::workloads));
    c.set(21, supplied);
    call.record(supplied);
    c.set({{22, training.address}, {19, club.address}});
    c.set(27, c.toc(slot::staff_table));
    c.set(28, c.toc(slot::running));
    c.set(29, c.toc(slot::messages));
    c.set(30, c.toc(slot::literals));
    call.push(0xd0);
    for (unsigned i = 0; i < 4; ++i) c.set(7 - i, c.u32(c.r(8) + 4 * i));
    c.set(3, c.u16(c.r(8) + 0x10));
    c.set(0, c.u16(c.r(8) + 0x12));
    for (unsigned i = 0; i < 4; ++i) c.put32(c.sp() + 0x74 + 4 * i, c.r(7 - i));
    c.put16(c.sp() + 0x84, c.r(3));
    c.put16(c.sp() + 0x86, c.r(0));
    if (!supplied) {
        c.set({{3, club.address}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
        call.owned<try_modern_human_manager>(0x1014c2e0, 0x103d2bac);
        c.set(0, Word(std::int8_t(c.r(3))));
        call.record(c.r(0));
        if (!c.r(0)) return call.finish<19>(0xd0, c.r(3));
    }
    c.set(3, club.address);
    call.owned<try_modern_database>(0x100c7d00, 0x103d2bbc);
    c.set(0, Word(std::int8_t(c.r(3))));
    call.record(c.r(0));
    if (c.r(0)) return call.finish<19>(0xd0, c.r(3));
    c.compare_logical(0, supplied, 0);
    if (!supplied) c.set(21, club.manager(c));
    c.set({{3, training.address}, {4, c.r(21)}});
    call.manager(0x103d5d50, 0x103d2bdc);
    const auto grid = c.r(3);
    c.set({{31, grid}, {3, club.address}});
    call.owned<try_modern_database>(0x100c9bb0, 0x103d2be8);
    const auto lead = c.r(3), members = c.sp() + 0x60;
    c.set({{0, lead}, {3, club.address}, {19, lead}, {4, members}});
    call.owned<try_modern_database>(0x100c9c90, 0x103d2bfc);
    detail::CoachGrid(call, grid, lead, members).refresh();
    call.finish<19>(0xd0, c.r(3));
}

} // namespace cm::aot::training

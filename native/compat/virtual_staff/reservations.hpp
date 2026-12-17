#pragma once
#include "call.hpp"
#include "engine/virtual_staff/pool.hpp"
#include "engine/virtual_staff/positions.hpp"

namespace cm::aot::virtual_staff {
// Resolve the bases separately. In particular the first output may
// alias the player-count cell read by the second publication.
inline void reserve(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10431e30, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(3, c.toc(slot::players));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.save_link();
    call.byte(5);
    const bool match = c.r(0) != 0;
    c.set(5, c.toc(slot::people));
    call.allocate_frame(0x70);
    c.set(31, c.toc(slot::texts));
    const bool home = std::int8_t(c.r(6)) != 0;
    const auto index = std::int16_t(c.r(4));
    const auto block = rules::block(index, match, home);
    if (match) call.byte(6);
    c.set(0, Word(index));
    if (match && !home)
        c.compare(0, index, -1);
    else
        call.record(c.r(0));
    if (match && index < 0) {
        c.compare(0, index, -2);
        if (index != -2) c.compare(0, index, -3);
    }
    switch (block.action) {
    case rules::Reservation::leave:
        break;
    case rules::Reservation::report:
        call.alert({0x5e6, 0x40, 0x38, 0x10431f78});
        c.set(3, c.toc(slot::running));
        c.set(0, 0);
        c.put8(c.r(3), 0);
        break;
    case rules::Reservation::assign: {
        const auto offset = Word(block.offset);
        if (index < 0 || (match && home)) {
            c.set(4, c.u32(c.r(5)));
            if (index >= 0) c.set(5, offset);
            c.set(0, c.r(4) + offset);
        } else {
            c.set(4, match ? Word(index) * 2 : Word(index));
            c.set(5, c.u32(c.r(5)));
            c.set(4, offset);
            c.set(0, c.r(5) + offset);
        }
        c.put32(c.r(7), c.r(0));
        const auto players = c.u32(c.r(3));
        if (index < 0) c.set(3, players);
        c.set(0, players + offset);
        c.put32(c.r(8), c.r(0));
        break;
    }
    }
    call.restore<30>(0x70);
}

inline void release_team(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430790, services);
    auto& c = call.cpu;
    call.save<27>();
    c.set(6, c.toc(slot::managers));
    c.set(29, c.r(4));
    c.set(30, c.toc(slot::tactics));
    c.set(5, 0);
    c.set(31, c.toc(slot::people));
    call.push(0x50);
    const auto manager = c.i16(c.r(6) + 0x2c58);
    c.set(0, Word(manager) * 0x2c0);
    c.set(4, c.r(6) + c.r(0));
    c.set(4, c.u32(c.r(4) + 4));
    c.compare_logical(0, c.r(4), 0);
    auto index = std::int16_t(rules::shared_pair);
    if (c.r(4)) {
        c.set(4, c.u32(c.r(4)));
        c.set(0, c.u32(c.r(31)));
        index = rules::reservation_index(c.r(0), c.r(4));
        c.set(4, c.r(0) - c.r(4));
    }
    c.set(0, Word(index) * 4);
    c.set({{28, c.r(29) + 0x98}, {3, c.r(3) + c.r(0)}, {27, 0}});
    c.put32(c.r(3) + Manager::reservations, 0);

    // Detach both tactical links. The first notification can replace
    // the squad member or tactics object before the second one.
    for (Word i = 0;; ++i) {
        s.step(0x10430858);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::squad_places);
        if (i == rules::squad_places) break;
        if (call.temporary(c.r(28))) {
            call.detach(c.r(29), c.r(28), 0x10430830);
            c.set(0, 0);
            c.put32(c.r(28), 0);
        }
        c.set({{27, i + 1}, {28, c.r(28) + 4}});
    }
    call.finish<27>(0x50, c.r(3));
}
} // namespace cm::aot::virtual_staff

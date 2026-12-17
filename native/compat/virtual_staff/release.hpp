#pragma once
#include "call.hpp"
#include "engine/virtual_staff/positions.hpp"
#include "engine/virtual_staff/pool.hpp"
#include "play_stretch.hpp"

namespace cm::aot::virtual_staff {
struct Fixture {
    Word address;
    Word team(guest::Cpu c, bool home) const {
        return c.u32(address + (home ? generated_squads::record_home : generated_squads::record_away));
    }
    Word status(guest::Cpu c, bool home) const { return c.u8(address + (home ? 0x40 : 0x41)); }
};

inline bool restore_club(Call& call, Fixture fixture, bool home) {
    auto& c = call.cpu;
    const auto flag = home ? 23u : 29u;
    call.byte(flag);
    if (c.r(0)) return false;
    c.set(25, c.r(26) + Manager::reservations);
    c.set(0, fixture.team(c, home));
    c.set(3, c.u32(c.r(27) + c.r(25)));
    c.compare_logical(0, c.r(3), c.r(0));
    if (c.r(3) != c.r(0)) return false;
    c.set({{3, c.r(27)}, {4, c.r(24)}, {5, 0}, {6, 0}});
    call.bases(home ? 0x104305c0 : 0x10430614);
    call.reload_bases(c.r(27), c.r(27) + c.r(25));
    call.staff(0x10432000, home ? 0x104305d4 : 0x10430628);
    c.set(flag, 1);
    return true;
}

// The slot address remains fixed. Each tactics call gets the current
// club from the fixture, even if the other call just changed it.
inline void detach_side(Call& call, Fixture fixture, bool home) {
    auto& c = call.cpu;
    call.byte(home ? 23 : 29);
    if (c.r(0)) return;
    const auto cursor = home ? 23u : 26u;
    c.set(3, fixture.team(c, home));
    c.set(25, 0);
    c.set(cursor, c.r(3) + generated_squads::squad_list);
    for (Word i = 0;; ++i) {
        c.s.step(home ? 0x104306b0 : 0x10430730);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::squad_places);
        if (i == rules::squad_places) break;
        if (call.temporary(c.r(cursor))) {
            for (bool national : {true, false}) {
                c.set(3, c.u32(c.r(30)));
                c.set(6, national);
                c.set(4, fixture.team(c, home));
                c.set(7, 1);
                if (!national) c.set(5, c.u32(c.r(cursor)));
                call.tactics((home ? 0x10430688u : 0x10430708u) + (national ? 0 : 0x18));
            }
            c.set(0, 0);
            c.put32(c.r(cursor), 0);
        }
        c.set({{25, i + 1}, {cursor, c.r(cursor) + 4}});
    }
}

inline void release_match(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430550, services);
    auto& c = call.cpu;
    call.save<23>();
    c.set(30, c.toc(slot::tactics));
    c.set(27, c.r(3));
    c.set(31, c.toc(slot::people));
    c.set({{28, c.r(4)}, {23, 0}, {29, 0}, {24, 0}, {26, 0}});
    const Fixture fixture{c.r(28)};
    call.push(0x70);
    // Prefer the home team if both refer to the same reservation.
    // A slot can restore one side only. Slot 16 is included here.
    for (Word i = 0;; ++i) {
        s.step(0x10430634);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::shared_pair + 1);
        if (i > rules::shared_pair) break;
        if (!restore_club(call, fixture, true)) restore_club(call, fixture, false);
        c.set({{26, c.r(26) + 4}, {24, i + 1}});
    }
    detach_side(call, fixture, true);
    detach_side(call, fixture, false);

    call.rewind(c.r(27));
    for (;;) {
        call.next(c.r(27), 0x1043076c);
        c.set(4, c.r(3));
        call.record(c.r(4));
        if (!c.r(4)) break;
        c.set(0, c.u32(c.r(4)));
        c.compare_logical(0, c.r(0), fixture.address);
        if (c.r(0) == fixture.address) {
            c.set(3, c.r(27) + Manager::matches);
            call.list(0x10738e60, 0x1043075c);
            break;
        }
        s.step(0x10430764);
    }
    call.finish<23>(0x70, c.r(3));
}
} // namespace cm::aot::virtual_staff

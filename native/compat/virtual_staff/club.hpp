#pragma once
#include "release.hpp"
#include <bit>

namespace cm::aot::virtual_staff {
namespace detail {
inline void select_manager(Call& call) {
    auto& c = call.cpu;
    c.set(0, Word(c.i16(c.r(5) + 0x2c58)) * 0x2c0);
    c.set(3, c.r(5) + c.r(0));
    c.set(4, c.u32(c.r(3) + 4));
    c.compare_logical(0, c.r(4), 0);
    if (c.r(4)) {
        c.set(3, c.toc(slot::people));
        c.set(4, c.u32(c.r(4)));
        c.set(0, c.u32(c.r(3)));
        const auto index = rules::reservation_index(c.r(0), c.r(4));
        c.set(3, c.r(0) - c.r(4));
        c.set(0, c.r(3) - 1);
        c.set(30, Word(index));
    } else
        c.set(30, rules::shared_pair);
    c.set(0, c.r(30));
    c.set(25, c.r(0) * 4);
    c.set(31, c.r(27) + c.r(25));
}

inline bool already_assigned(Call& call, Word back) {
    auto& c = call.cpu;
    c.set({{3, c.r(27)}, {4, c.r(28)}});
    call.staff(0x10430880, back);
    call.byte(3);
    return c.r(0) != 0;
}

inline Word reservation(guest::Cpu c) {
    return c.r(31) + Manager::reservations;
}

// First look for an active match using the displaced club. The home
// test after a match reloads the reservation, even on the away path.
inline bool move_to_match(Call& call) {
    auto& c = call.cpu;
    call.rewind(c.r(27), true);
    c.set(26, c.r(25) + Manager::reservations);
    for (;;) {
        c.s.step(0x10430434);
        call.next(c.r(27), 0x1043043c);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(5, c.u32(c.r(3)));
        c.set(4, c.u32(c.r(27) + c.r(26)));
        const Fixture fixture{c.r(5)};
        c.set(6, fixture.team(c, true));
        c.compare_logical(0, c.r(6), c.r(4));
        if (c.r(6) != c.r(4)) {
            c.set(0, fixture.team(c, false));
            c.compare_logical(0, c.r(0), c.r(4));
            if (c.r(0) != c.r(4)) continue;
        }
        c.set(0, c.u32(reservation(c)));
        c.set(7, c.sp() + 0x3c);
        c.set(4, Word(c.i16(c.r(3) + 4)));
        c.set(3, c.r(27));
        c.set(0, Word(std::countl_zero(c.r(0) - c.r(6))));
        c.set({{5, 1}, {6, c.r(0) >> 5}});
        call.bases(0x10430414);
        call.reload_bases(c.r(27), reservation(c));
        call.staff(0x10432000, 0x10430428);
        c.set(29, 1);
        return true;
    }
}

// Only the 16 private slots can be a second reservation.
inline void move_to_another_slot(Call& call) {
    auto& c = call.cpu;
    c.set({{6, c.r(30)}, {3, c.r(25) + Manager::reservations}, {4, 0}, {7, 0}});
    for (Word i = 0;; ++i) {
        c.s.step(0x104304c0);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::shared_pair);
        if (i == rules::shared_pair) return;
        c.compare(0, std::int32_t(i), std::int32_t(c.r(6)));
        if (i != c.r(6)) {
            c.set(5, c.r(7) + Manager::reservations);
            c.set(0, c.u32(c.r(27) + c.r(3)));
            c.set(5, c.u32(c.r(27) + c.r(5)));
            c.compare_logical(0, c.r(5), c.r(0));
            if (c.r(5) == c.r(0)) {
                c.set({{3, c.r(27)}, {5, 0}, {6, 0}});
                call.bases(0x10430498);
                call.reload_bases(c.r(27), reservation(c));
                call.staff(0x10432000, 0x104304ac);
                c.set(29, 1);
                return;
            }
        }
        c.set({{7, c.r(7) + 4}, {4, i + 1}});
    }
}

inline void displace(Call& call) {
    auto& c = call.cpu;
    c.set(0, c.u32(reservation(c)));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) return;
    const bool moved = move_to_match(call);
    call.byte(29);
    if (!moved) move_to_another_slot(call);
    call.byte(29);
    if (!c.r(0)) {
        c.set(4, c.u32(reservation(c)));
        c.set({{3, c.r(27)}, {5, 0}});
        call.staff(0x10430790, 0x104304e4);
    }
}
} // namespace detail

inline void prepare_club(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430330, services);
    auto& c = call.cpu;
    call.save<25>();
    c.set(5, c.toc(slot::managers));
    c.set({{27, c.r(3)}, {28, c.r(4)}});
    call.push(0x60);
    detail::select_manager(call);
    c.set(0, c.u32(detail::reservation(c)));
    c.compare_logical(0, c.r(0), c.r(28));
    if (c.r(0) != c.r(28) || !detail::already_assigned(call, 0x104303a8)) {
        detail::displace(call);
        if (!detail::already_assigned(call, 0x104304f0)) {
            c.set({{3, c.r(27)}, {4, c.r(30)}, {5, 0}, {6, 0}});
            call.bases(0x10430514);
            c.set(5, c.u32(c.sp() + 0x3c));
            c.set(3, c.r(27));
            c.set(6, c.u32(c.sp() + 0x38));
            c.set({{4, c.r(28)}, {7, 0}, {8, 0}});
            call.staff(0x10430bc0, 0x10430530);
        }
        c.put32(detail::reservation(c), c.r(28));
    }
    call.finish<25>(0x60, c.r(3));
}
} // namespace cm::aot::virtual_staff

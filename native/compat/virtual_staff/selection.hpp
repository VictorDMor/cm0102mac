#pragma once
#include "engine/virtual_staff/selection.hpp"
#include "guest_abi.hpp"
#include "semantic_dependency_dispatch.hpp"
#include <array>

namespace cm::aot::virtual_staff {
using Word = std::uint32_t;
namespace rules = cm::engine::virtual_staff;
namespace club {
inline constexpr Word nation = 0x2c, league = 0x30;
}
inline constexpr Word nation_id = 0x68;
inline constexpr std::array excluded_clubs{-0x7208, -0x7204};
inline constexpr std::array excluded_leagues{-0x6854, -0x6850, -0x684c, -0x6930, -0x683c};

inline bool matches_id(guest::Cpu& c, std::int32_t cell, bool first) {
    c.set(3, c.toc(cell));
    if (first) c.set(4, c.u32(c.r(4)));
    c.set(0, c.u32(c.r(3)));
    c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
    return c.r(4) == c.r(0);
}

inline void eligible_club(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    s.step(0x10432450);
    c.set(0, c.u32(c.r(4) + club::nation));
    c.compare_logical(0, c.r(0), 0);
    const bool eligible = rules::eligible(c.r(0) != 0, [&](unsigned i) {
        s.step(i == 0 ? 0x10432464 : 0x10432478);
        return matches_id(c, excluded_clubs[i], !i);
    });
    c.set(3, eligible);
    c.finish();
}

inline void additional_league(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    s.step(0x104324a0);
    c.set(5, c.u32(c.r(3) + club::nation));
    c.compare_logical(0, c.r(5), 0);
    const auto domestic = [&] {
        if (!c.r(5)) return false;
        c.set(4, c.toc(-0x7a24));
        c.set(5, c.u32(c.r(5) + nation_id));
        c.set(0, c.u32(c.r(4)));
        c.compare(0, std::int32_t(c.r(5)), std::int32_t(c.r(0)));
        return c.r(5) == c.r(0);
    };
    const auto has_league = [&] {
        c.set(4, c.u32(c.r(3) + club::league));
        c.compare_logical(0, c.r(4), 0);
        return c.r(4) != 0;
    };
    const bool allowed = rules::additional_league(domestic(), has_league, [&](unsigned i) {
        s.step(i == 0 ? 0x104324cc : 0x104324d0 + 16 * i);
        return matches_id(c, excluded_leagues[i], !i);
    });
    c.set(3, allowed);
    c.finish();
}
} // namespace cm::aot::virtual_staff

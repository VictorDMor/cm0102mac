#pragma once
#include "ranking.hpp"

namespace cm::aot::domestic_awards {
// The two Finnish layouts use the same selectors. The expanded one
// advances four monthly awards to the following year. The older one
// advances just one and passes the year without incrementing it.
template<bool legacy> void finnishPrizes(State& s, Port* port) {
    constexpr Word entry = legacy ? 0x106b2060 : 0x106af6c0;
    Selection f(s, entry, port);
    f.start<27>(0x70, {15, 10}, 29, {-0x699c, -0x698c, -0x7594});
    if (f.due(0x50, entry + 0x3c)) {
        f.world(0, Scope::either, entry + 0xb4, 0);
        f.world(1, Scope::clubAndPlayer, entry + 0xec, 0, 17, 21);
        f.world(2, Scope::player, entry + 0x124, 1);
        f.manager(3, 30, entry + 0x13c);
        f.player(4, 30, entry + 0x174, 2);
        f.team(legacy ? 6 : 7, 30, entry + 0x188);
        f.player(legacy ? 8 : 9, 29, entry + 0x1c0, 2);
        f.team(legacy ? 9 : 12, 29, entry + 0x1d4);
    }
    if (f.rollover(29, entry + 0x1e0)) {
        if constexpr (legacy) {
            f.advance(5, 0x106b226c);
        } else {
            constexpr Word slots[] = {5, 6, 10, 11};
            auto& c = f.c;
            for (Word i = 0; i < 4; ++i) {
                c.set(3, c.u16(f.today + 2));
                c.set(4, c.u32(f.group.awards()));
                c.set(0, c.r(3) + 1);
                c.set(3, c.u32(Group::slot(c.r(4), slots[i])));
                c.set(4, c.r(0) & 0xffff);
                f.owned<try_modern_month_award>(0x10442f70, 0x106af8d4 + 0x18 * i);
            }
        }
    }
    f.update(legacy ? 0x106b2278 : 0x106af928);
    f.finish<27>(0x70, f.c.r(3));
}

inline void publishFinland(State& s, Port* port) { finnishPrizes<false>(s, port); }
inline void publishOldFinland(State& s, Port* port) { finnishPrizes<true>(s, port); }

inline void publishOldFrance(State& s, Port* port) {
    Ranking f(s, 0x106b2950, port);
    f.start<26, 27>(0x80, {20, 11}, 29, {-0x67b4, -0x67b0, -0x7a00});
    if (f.due(0x60, 0x106b298c)) f.frenchRankings(0x106b2a14, 26);
    if (f.due(0x58, 0x106b2ae0, {6, 5})) {
        f.manager(0, 30, 0x106b2b38);
        f.player(3, 30, 0x106b2b70, 17, 23);
        for (Word i = 0; i < 2; ++i) {
            const Word slot = 7 + i * 4, league = 30 - i, back = 0x106b2ba8 + 0xa8 * i;
            f.player(slot, league, back, 17);
            f.player(slot + 2, league, back + 0x38, 17, -1, 1);
            f.player(slot + 1, league, back + 0x70, 2, -1, 0x7e);
        }
    }
    f.update(0x106b2ccc);
    f.finish<26>(0x80, f.c.r(3));
}

template<bool legacy> void irishPrizes(State& s, Port* port) {
    constexpr Word entry = legacy ? 0x106b3b60 : 0x106b0ab0;
    Ranking f(s, entry, port);
    f.start<26, 27>(0x70, {1, 4}, 29, {-0x69b4, -0x69b0, -0x7574});
    if (f.due(0x50, entry + 0x3c)) {
        f.firstNational(0, entry + 0xc4, 26, 16);
        auto& c = f.c;
        c.set({{0, f.any}, {5, 0}});
        c.put32(c.sp() + 0x38, f.any);
        c.set({{0, 23}, {3, f.group.address}, {4, f.today}});
        c.put32(c.sp() + 0x3c, 0);
        c.set({{6, c.r(26)}, {8, f.any}, {9, f.any}});
        c.put32(c.sp() + 0x40, 23);
        c.set(10, f.any);
        c.set(5, c.u32(f.group.awards()));
        c.set(7, c.u32(c.r(31)));
        c.set(5, c.u32(c.r(5) + 4));
        f.publish(entry + 0x104);
        f.category(2, 5, legacy ? 8 : 10, entry + 0x140, 26);

        for (Word i = 0; i < 2; ++i) {
            const Word slot = (legacy ? 4 : 5) + 7 * i, league = 30 - i, back = entry + 0x178 + 0xd4 * i;
            f.player(slot, league, back, 17);
            f.player(slot + 1, league, back + 0x38, 17, 23);
            f.player(slot + 2, league, back + 0x70, 2);
            f.team(slot + 3, league, back + 0x84);
            // The legacy selector uses the top division twice. The
            // second award itself is still bound to division two.
            f.manager(slot + 4, legacy ? 30 : league, back + 0x9c);
        }
    }
    if (f.rollover(26, entry + 0x2f4)) {
        if constexpr (!legacy) f.advance(3, 0x106b0dd0);
        f.advance(legacy ? 9 : 10, legacy ? 0x106b3e80 : 0x106b0de0);
        f.advance(legacy ? 16 : 17, legacy ? 0x106b3e90 : 0x106b0df0);
    }
    f.update(legacy ? 0x106b3e9c : 0x106b0dfc);
    f.finish<26>(0x70, f.c.r(3));
}

inline void publishIreland(State& s, Port* port) { irishPrizes<false>(s, port); }
inline void publishOldIreland(State& s, Port* port) { irishPrizes<true>(s, port); }
} // namespace cm::aot::domestic_awards

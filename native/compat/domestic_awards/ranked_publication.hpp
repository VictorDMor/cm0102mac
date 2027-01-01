#pragma once
#include "ranking.hpp"

namespace cm::aot::domestic_awards {
inline void publishBelgium(State& s, Port* port) {
    Ranking f(s, 0x1043a520, port);
    f.pair(0x80, {29, 11}, -0x6780, -0x6784);
    if (f.due(0x60, 0x1043a564)) f.national(1, 8, -0x7510, 0x1043a5ec);
    if (f.due(0x58, 0x1043a604, {6, 5})) {
        f.manager(0, 31, 0x1043a65c);
        f.player(3, 31, 0x1043a694, 2);
        f.player(4, 31, 0x1043a6cc, 17, -1, 1);
        f.player(5, 31, 0x1043a704, 17, 23);
        f.player(7, 30, 0x1043a73c, 2);
        f.player(10, 4, 0x1043a778, 2);
        f.player(8, 30, 0x1043a7b0, 17, 23);
    }
    f.update(0x1043a7bc);
    f.restore<28>(0x80);
}

inline void publishDenmark(State& s, Port* port) {
    Ranking f(s, 0x1043ce70, port);
    f.start<27>(0x80, {20, 11}, 29, {-0x6798, -0x6794, -0x6790});
    if (f.due(0x60, 0x1043ceac)) f.national(0, 7, -0x750c, 0x1043cf34);
    if (f.due(0x58, 0x1043cf4c, {6, 5})) {
        for (Word i = 0; i < 3; ++i) {
            f.player(2 + i * 3, 31 - i, 0x1043cfc4 + i * 0x70, 17);
            f.player(3 + i * 3, 31 - i, 0x1043cffc + i * 0x70, 17, 21);
        }
    }
    f.update(0x1043d0e8);
    f.finish<27>(0x80, f.c.r(3));
}

inline void publishFrance(State& s, Port* port) {
    Ranking f(s, 0x1043ee70, port);
    f.start<25>(0x90, {20, 11}, 28, {-0x67b8, -0x67b4, -0x67b0, -0x7a00});
    if (f.due(0x60, 0x1043eeb0)) f.frenchRankings();
    if (f.due(0x58, 0x1043f004, {6, 5})) {
        f.manager(0, 30, 0x1043f05c);
        f.player(3, 30, 0x1043f094, 17, 23);
        for (Word i = 0; i < 3; ++i) {
            const Word slot = 8 + i * 5, league = 30 - i, back = 0x1043f0cc + 0xbc * i;
            f.player(slot, league, back, 17);
            f.player(slot + 2, league, back + 0x38, 17, -1, 1);
            f.player(slot + 1, league, back + 0x70, 2, -1, 0x7e);
            f.team(slot - 1, league, back + 0x84);
        }
    }
    f.update(0x1043f2d4);
    f.finish<25>(0x90, f.c.r(3));
}

inline void publishHolland(State& s, Port* port) {
    Ranking f(s, 0x10440320, port);
    f.start<26, 27>(0x80, {20, 11}, 29, {-0x6758, -0x6754, -0x7a28});
    if (f.due(0x60, 0x1044035c)) f.dutchRankings();
    if (f.due(0x58, 0x10440440, {25, 2})) {
        f.manager(0, 30, 0x10440498);
        f.player(1, 30, 0x104404d0, 17, -1, 1);
        f.player(2, 30, 0x10440508, 17, 21);
        f.player(4, 30, 0x10440540, 17);
        f.player(5, 30, 0x10440578, 2);
        f.player(8, 29, 0x104405b0, 17);
    }
    f.update(0x104405bc);
    f.finish<26>(0x80, f.c.r(3));
}

inline void publishItaly(State& s, Port* port) {
    Selection f(s, 0x10441bc0, port);
    f.start<22>(0x80, {6, 5}, 24, {-0x6770, -0x676c, -0x6768, -0x6764, -0x6760, -0x675c, -0x7488, -0x7a14});
    if (f.due(0x50, 0x10441c10)) {
        f.manager(2, 30, 0x10441c68);
        for (Word i = 0; i < 3; ++i) f.manager(12 + 5 * i, 29 - i, 0x10441c80 + 0x18 * i);
        if (f.expanded())
            for (Word i = 0; i < 3; ++i) f.manager(27 + 5 * i, 26 - i, 0x10441cd8 + 0x18 * i);

        f.player(3, 30, 0x10441d40, 17);
        f.player(4, 30, 0x10441d78, 17, 23);
        f.player(6, 30, 0x10441db0, 17, -1, 6);
        f.player(7, 30, 0x10441de8, 17, -1, 1);
        f.player(5, 30, 0x10441e20, 2);
        f.player(8, 30, 0x10441e58, 2, -1, 0, Nationality::domestic);
        f.player(9, 30, 0x10441e94, 2, -1, 0, Nationality::foreign);
        for (Word i = 0; i < 3; ++i) {
            f.player(13 + 5 * i, 29 - i, 0x10441ecc + 0x70 * i, 17);
            f.player(14 + 5 * i, 29 - i, 0x10441f04 + 0x70 * i, 2);
        }
        if (f.expanded()) {
            for (Word i = 0; i < 3; ++i) {
                f.player(28 + 5 * i, 26 - i, 0x1044202c + 0x70 * i, 17);
                f.player(29 + 5 * i, 26 - i, 0x10442064 + 0x70 * i, 2);
            }
        }

        f.team(1, 30, 0x10442158);
        for (Word i = 0; i < 3; ++i) f.team(11 + 5 * i, 29 - i, 0x1044216c + 0x14 * i);
        if (f.expanded())
            for (Word i = 0; i < 3; ++i) f.team(26 + 5 * i, 26 - i, 0x104421b8 + 0x14 * i);
    }
    f.update(0x104421ec);
    f.finish<22>(0x80, f.c.r(3));
}

inline void publishSweden(State& s, Port* port) {
    Ranking f(s, 0x1044a330, port);
    f.start<27, 28>(0x70, {1, 11}, 30, {-0x67d0, -0x7514});
    if (f.due(0x50, 0x1044a368)) {
        f.swedishManager();
        f.category(1, 0, 10, 0x1044a408);
        f.category(2, 3, 10, 0x1044a444);
        constexpr Word positions[] = {1, 6, 56, 64};
        for (Word i = 0; i < 4; ++i) f.world(3 + i, Scope::either, 0x1044a47c + 0x38 * i, positions[i]);
        f.player(8, 30, 0x1044a55c, 2);
    }
    f.update(0x1044a568);
    f.finish<27>(0x70, f.c.r(3));
}
} // namespace cm::aot::domestic_awards

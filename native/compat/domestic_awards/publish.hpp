#pragma once
#include "selection.hpp"

namespace cm::aot::domestic_awards {
inline void publishArgentina(State& s, Port* port) {
    Daily f(s, 0x10435b20, port);
    f.save<32>();
    f.push(0x40);
    f.update(0x10435b30);
    f.restore<32>(0x40);
}

inline void publishBrazil(State& s, Port* port) {
    Selection f(s, 0x1043be20, port);
    f.start<16>(0xb0, {10, 6}, 18, {-0x6b80, -0x6b4c, -0x6b78, -0x6b58, -0x6b6c, -0x6b40, -0x6b30,
                                      -0x6b70, -0x6b50, -0x6b64, -0x6b34, -0x6b5c, -0x6b7c, -0x6b88});
    if (f.due(0x60, 0x1043be88)) {
        // Twelve competitions in July, each with three individual prizes.
        for (Word i = 0; i < 12; ++i) {
            const Word slot = 11 + i * 4, league = 29 - i, back = 0x1043bf00 + 0xa8 * i;
            f.player(slot, league, back, 17);
            f.player(slot + 1, league, back + 0x38, 2);
            f.player(slot + 2, league, back + 0x70, 17, -1, 1);
        }
    }
    if (f.due(0x58, 0x1043c6c0, {16, 11})) {
        for (Word i = 0; i < 2; ++i) {
            const Word slot = 1 + i * 5, league = 31 - i, back = 0x1043c738 + 0xbc * i;
            f.player(slot, league, back, 17);
            f.team(slot + 3, league, back + 0x14);
            f.player(slot + 1, league, back + 0x4c, 2);
            f.player(slot + 2, league, back + 0x84, 17, 21);
        }
    }
    f.update(0x1043c884);
    f.finish<16>(0xb0, f.c.r(3));
}

inline void publishEngland(State& s, Port* port) {
    Selection f(s, 0x1043df40, port);
    f.start<25>(0x90, {5, 3}, 27, {-0x6874, -0x67ac, -0x67a8, -0x67a4, -0x67a0});
    if (f.due(0x60, 0x1043df84)) {
        f.player(0, 31, 0x1043dffc, 17);
        f.player(1, 31, 0x1043e034, 17, 21);
        for (Word i = 0; i < 4; ++i) f.team(7 + 6 * i, 31 - i, 0x1043e048 + 0x14 * i);
        if (f.expanded()) f.team(31, 27, 0x1043e0a8);
    }
    if (f.due(0x58, 0x1043e0c0, {30, 4})) {
        for (Word i = 0; i < 4; ++i) f.manager(6 + 6 * i, 31 - i, 0x1043e118 + 0x18 * i);
        if (f.expanded()) f.manager(30, 27, 0x1043e188);
    }
    if (f.rollover(27, 0x1043e194)) {
        // Managers first for the main four divisions. The optional
        // division reverses that order, after a fresh check of its flag.
        for (Word i = 0; i < 4; ++i) f.advance(3 + 6 * i, 0x1043e1c0 + 0x10 * i);
        for (Word i = 0; i < 4; ++i) {
            f.advance(4 + 6 * i, 0x1043e200 + 0x20 * i);
            f.advance(5 + 6 * i, 0x1043e210 + 0x20 * i);
        }
        if (f.expanded()) {
            f.advance(28, 0x1043e290);
            f.advance(29, 0x1043e2a0);
            f.advance(27, 0x1043e2b0);
        }
    }
    f.update(0x1043e2bc);
    f.finish<25>(0x90, f.c.r(3));
}

inline void publishGermany(State& s, Port* port) {
    Selection f(s, 0x1043fac0, port);
    f.start<27>(0x70, {6, 5}, 29, {-0x673c, -0x6738, -0x7af4});
    if (f.due(0x50, 0x1043fafc)) {
        constexpr Word positions[] = {1, 2, 4, 16, 64};
        for (Word i = 0; i < 5; ++i)
            f.world(i, Scope::clubAndPlayer, 0x1043fb74 + 0x38 * i, positions[i]);
        f.player(9, 30, 0x1043fc8c, 2);
        f.player(13, 29, 0x1043fcc4, 2);
        f.world(5, Scope::clubAndPlayer, 0x1043fcfc, Selection::any);
        f.manager(8, 30, 0x1043fd14);
        f.manager(12, 29, 0x1043fd2c);
    }
    if (f.rollover(29, 0x1043fd38)) {
        f.advance(7, 0x1043fd64);
        f.advance(11, 0x1043fd74);
    }
    f.update(0x1043fd80);
    f.finish<27>(0x70, f.c.r(3));
}

inline void publishJapan(State& s, Port* port) {
    Selection f(s, 0x10442740, port);
    constexpr Occasion day{20, 11};
    f.single(0x70, day, -0x683c);
    if (f.due(0x50, 0x1044277c, day)) {
        f.player(1, 31, 0x104427f4, 17);
        f.player(2, 31, 0x1044282c, 2);
        f.player(3, 31, 0x10442864, 17, 21);
        f.manager(0, 31, 0x1044287c);
        f.team(5, 31, 0x10442890);
        f.c.set(4, f.c.toc(-0x6930));
        f.c.set(3, f.group.address);
        f.team(7, 4, 0x104428a8);
    }
    f.update(0x104428b4);
    f.restore<29>(0x70);
}

inline void publishNorway(State& s, Port* port) {
    Selection f(s, 0x10447770, port);
    constexpr Occasion day{20, 10};
    f.single(0x60, day, -0x7504);
    if (f.due(0x48, 0x104477ac, day)) {
        constexpr Word positions[] = {0, 1, 6, 24, 64};
        for (Word i = 0; i < 5; ++i) f.world(i, Scope::either, 0x10447824 + 0x38 * i, positions[i]);
    }
    if (f.rollover(31, 0x10447910)) {
        f.advance(6, 0x10447944, true);
        f.advance(7, 0x1044795c, true);
        f.advance(9, 0x10447974, true);
        f.advance(10, 0x1044798c, true);
    }
    f.update(0x10447998);
    f.restore<29>(0x60);
}

inline void publishPortugal(State& s, Port* port) {
    Selection f(s, 0x104480f0, port);
    f.pair(0x70, {6, 5}, -0x67f0, -0x67f4);
    if (f.due(0x50, 0x10448134)) {
        for (Word i = 0; i < 2; ++i) {
            const Word slot = 6 * i, league = 31 - i, back = 0x104481ac + 0xd4 * i;
            f.player(slot + 2, league, back, 12);
            f.player(slot + 3, league, back + 0x38, 2);
            f.player(slot + 1, league, back + 0x70, 17);
            f.team(slot + 4, league, back + 0x84);
            f.manager(slot + 5, league, back + 0x9c);
        }
    }
    f.update(0x10448328);
    f.restore<28>(0x70);
}

inline void publishScotland(State& s, Port* port) {
    Selection f(s, 0x10448f90, port);
    f.start<25>(0x70, {23, 4, 6}, 27, {-0x67cc, -0x67c8, -0x67c4, -0x67c0, -0x7a1c});
    if (f.due(0x48, 0x10448fd4)) {
        for (Word i = 0; i < 4; ++i) f.manager(7 + 6 * i, 30 - i, 0x1044902c + 0x18 * i);
        f.world(0, Scope::club, 0x104490ac, 0);
        f.world(2, Scope::club, 0x104490e4, 0, 17, 21);
        f.world(1, Scope::club, 0x1044911c, 0, 2);
        for (Word i = 0; i < 4; ++i) f.team(8 + 6 * i, 30 - i, 0x10449130 + 0x14 * i);
    }
    if (f.rollover(27, 0x10449178)) {
        for (Word i = 0; i < 4; ++i)
            for (Word j = 0; j < 3; ++j) f.advance(4 + 6 * i + j, 0x104491a4 + 0x30 * i + 0x10 * j);
    }
    f.update(0x10449260);
    f.finish<25>(0x70, f.c.r(3));
}

inline void publishSpain(State& s, Port* port) {
    Selection f(s, 0x10449bb0, port);
    f.pair(0x70, {16, 5}, -0x6808, -0x680c);
    if (f.due(0x50, 0x10449bf4)) {
        f.manager(0, 31, 0x10449c4c);
        f.player(3, 31, 0x10449c84, 2);
        f.player(6, 30, 0x10449cbc, 2);
        f.player(4, 31, 0x10449cf4, 18, -1, 1);
        f.player(7, 30, 0x10449d2c, 18, -1, 1);
        f.player(1, 31, 0x10449d64, 17);
    }
    f.update(0x10449d70);
    f.restore<28>(0x70);
}

inline void publishUsa(State& s, Port* port) {
    Selection f(s, 0x1044c5b0, port);
    constexpr Occasion day{25, 10};
    f.single(0x70, day, -0x7b70);
    if (f.due(0x50, 0x1044c5ec, day)) {
        f.manager(1, 31, 0x1044c644);
        f.player(3, 31, 0x1044c67c, 17, -1, 1);
        f.player(4, 31, 0x1044c6b4, 17, -1, 6);
        f.player(5, 31, 0x1044c6ec, 17, 21);
        f.player(2, 31, 0x1044c724, 2);
        f.team(6, 31, 0x1044c738);
    }
    if (f.rollover(31, 0x1044c744)) f.advance(0, 0x1044c770);
    f.update(0x1044c77c);
    f.restore<29>(0x70);
}
} // namespace cm::aot::domestic_awards

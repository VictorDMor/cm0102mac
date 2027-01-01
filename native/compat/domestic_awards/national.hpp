#pragma once
#include "ranking.hpp"

namespace cm::aot::domestic_awards {
inline void publishAustralia(State& s, Port* port) {
    Selection f(s, 0x106ae5a0, port);
    constexpr Occasion day{20, 5};
    f.single(0x70, day, -0x7a44);
    if (f.due(0x50, 0x106ae5dc, day)) {
        f.player(4, 31, 0x106ae654, 17);
        f.player(5, 31, 0x106ae68c, 17, 21);
        f.player(6, 31, 0x106ae6c4, 17, -1, 1);
        f.player(7, 31, 0x106ae6fc, 2, -1, Word(-1));
        f.manager(8, 31, 0x106ae714);
    }
    if (f.rollover(31, 0x106ae720)) {
        for (Word slot = 1; slot <= 3; ++slot) f.advance(slot, 0x106ae73c + slot * 0x10);
    }
    f.update(0x106ae778);
    f.restore<29>(0x70);
}

inline void publishCroatia(State& s, Port* port) {
    Selection f(s, 0x106aed10, port);
    f.threeCells({30, 4}, -0x6a48, -0x6a44, -0x6a40);
    if (f.due(0x50, 0x106aed4c)) {
        f.player(1, 27, 0x106aedc4, 17);
        f.player(2, 27, 0x106aedfc, 2);
        f.player(4, 31, 0x106aee34, 17);
        f.player(5, 31, 0x106aee6c, 2);
        if (!nationalCroatianSecond(f.c)) {
            f.player(7, 30, 0x106aeea4, 17);
            f.player(8, 30, 0x106aeedc, 2);
        }
    }
    f.update(0x106aeee8);
    f.finish<27>(0x70, f.c.r(3));
}

inline void publishGreece(State& s, Port* port) {
    Ranking f(s, 0x106aff50, port);
    f.threeCells({30, 4}, -0x6a10, -0x6a0c, -0x7598);
    if (f.due(0x50, 0x106aff8c)) {
        auto& c = f.c;
        c.set({{6, f.any}, {0, 0}});
        c.put32(c.sp() + 0x38, f.any);
        c.set(3, f.group.address);
        c.set(5, c.toc(-0x7bb4));
        c.set(4, f.today);
        c.put32(c.sp() + 0x3c, 0);
        c.set({{8, f.any}, {9, f.any}, {10, f.any}});
        c.put32(c.sp() + 0x40, f.any);
        c.set(7, c.u32(f.group.awards()));
        c.set(6, c.u32(c.r(5)));
        c.set(5, c.u32(c.r(7)));
        c.set(6, c.u32(c.r(6) + 16));
        c.set(7, c.u32(c.r(27)));
        f.publish(0x106b0010);

        c.set(6, c.u32(c.r(27)));
        c.set({{4, 0}, {0, 17}, {3, f.group.address}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{4, f.today}, {8, c.r(6)}, {7, f.any}});
        c.put32(c.sp() + 0x3c, 17);
        c.set({{9, f.any}, {10, f.any}});
        c.set(5, c.u32(f.group.awards()));
        c.set(5, c.u32(c.r(5) + 4));
        f.owned<try_modern_nation_awards>(0x104459a0, 0x106b0048);

        for (Word i = 0; i < 2; ++i) {
            const Word slot = i * 4 + 3, league = 31 - i, back = 0x106b0080 + i * 0x88;
            f.player(slot, league, back, 17);
            f.manager(slot + 1, league, back + 0x18);
            f.player(slot + 2, league, back + 0x50, 2);
        }
    }
    f.update(0x106b0164);
    f.finish<27>(0x70, f.c.r(3));
}

inline void publishNorthernIreland(State& s, Port* port) {
    Ranking f(s, 0x106b1640, port);
    f.pair(0x70, {20, 4}, -0x6a4c, -0x6a50);
    if (f.due(0x50, 0x106b1684)) {
        f.national(0, 7, -0x7578, 0x106b170c, 16);
        for (Word i = 0; i < 2; ++i) {
            const Word slot = 2 + 6 * i, league = 31 - i, back = 0x106b1744 + 0xc0 * i;
            f.player(slot, league, back, 17);
            f.player(slot + 2, league, back + 0x38, 2);
            f.player(slot + 1, league, back + 0x70, 17, 21);
            f.manager(slot + 3, league, back + 0x88);
        }
    }
    if (f.rollover(30, 0x106b1898)) {
        f.advance(6, 0x106b18c4);
        f.advance(12, 0x106b18d4);
    }
    f.update(0x106b18e0);
    f.restore<28>(0x70);
}

inline void publishPoland(State& s, Port* port) {
    Selection f(s, 0x106b44c0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set(31, c.toc(-0x69fc));
    c.set(5, 4);
    f.spill(30);
    c.set({{30, f.today}, {4, 30}, {7, f.any}});
    f.spill(29);
    c.set(29, f.group.address);
    f.spill(28);
    c.set(28, c.toc(-0x7b58));
    f.push(0x70);
    if (f.due(0x50, 0x106b4504)) {
        f.player(1, 28, 0x106b457c, 17);
        f.player(2, 28, 0x106b45b4, 17, 21);
        f.manager(3, 28, 0x106b45cc);
        f.player(6, 31, 0x106b4604, 17);
        f.player(7, 31, 0x106b463c, 17, 21);
        f.manager(8, 31, 0x106b4654);
    }
    if (f.rollover(28, 0x106b4660)) {
        f.advance(4, 0x106b468c);
        f.advance(9, 0x106b469c);
    }
    f.update(0x106b46a8);
    f.restore<28>(0x70);
}

inline void publishWales(State& s, Port* port) {
    Selection f(s, 0x106b58d0, port);
    constexpr Occasion day{11, 4};
    f.competition(0x70, day, -0x6ae8);
    if (f.due(0x50, 0x106b590c, day)) {
        f.player(1, 29, 0x106b5984, 17);
        f.player(3, 29, 0x106b59bc, 2);
        f.player(2, 29, 0x106b59f4, 17, 21);
        f.manager(4, 29, 0x106b5a0c);
    }
    if (f.rollover(29, 0x106b5a18)) f.advance(5, 0x106b5a44);
    f.update(0x106b5a50);
    f.restore<29>(0x70);
}

struct NationalSelection : Selection {
    using Selection::Selection;

    void countryPlayer(Int nation, Word back) {
        c.set({{3, 0}, {0, 17}});
        c.put32(c.sp() + 0x38, 0);
        c.set(3, group.address);
        c.set(5, c.toc(nation));
        c.set(4, today);
        c.put32(c.sp() + 0x3c, 17);
        c.set({{6, any}, {7, any}, {8, any}});
        c.set(11, c.u32(group.awards()));
        c.set(10, any);
        c.set(9, c.u32(c.r(5)));
        c.set(5, c.u32(c.r(11)));
        owned<try_modern_nation_awards>(0x104459a0, back);
    }
    void divisionTeam(Word slot, Int cell, Word back) {
        c.set(4, c.toc(cell));
        c.set(3, group.address);
        c.set(5, c.u32(group.awards()));
        c.set(4, c.u32(c.r(4)));
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        owned<try_modern_nation_awards>(0x10446040, back);
    }
};

inline void publishRussia(State& s, Port* port) {
    NationalSelection f(s, 0x106b4c40, port);
    constexpr Occasion day{30, 10};
    f.competition(0x60, day);
    if (f.due(0x48, 0x106b4c74, day)) {
        f.countryPlayer(-0x758c, 0x106b4cf0);
        f.divisionTeam(2, -0x6acc, 0x106b4d08);
        f.divisionTeam(5, -0x6ac8, 0x106b4d20);
    }
    f.update(0x106b4d2c);
    f.restore<30>(0x60);
}

inline void publishTurkey(State& s, Port* port) {
    NationalSelection f(s, 0x106b52a0, port);
    constexpr Occasion day{30, 4};
    f.competition(0x60, day, -0x6a74);
    if (f.due(0x48, 0x106b52dc, day)) {
        f.countryPlayer(-0x75b0, 0x106b5358);
        f.manager(1, 29, 0x106b5370);
        f.team(3, 29, 0x106b5384);
        f.divisionTeam(5, -0x6a78, 0x106b539c);
    }
    f.update(0x106b53a8);
    f.restore<29>(0x60);
}
} // namespace cm::aot::domestic_awards

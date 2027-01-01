#pragma once
#include "group.hpp"
#include "compat/domestic_awards/calendar.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::tournament_awards {
using domestic_awards::Daily;

struct Publication : Daily {
    using Daily::Daily;

    // The World Cup and the legacy group keep a cell above the date
    // and group. Europe keeps the continent cell below that pair.
    void start(Word bytes, Int cell, bool european = false) {
        save<32>();
        spill(31);
        c.set(31, european ? today : c.toc(cell));
        spill(30);
        c.set(30, european ? group.address : today);
        spill(29);
        c.set(29, european ? c.toc(cell) : group.address);
        if (bytes != 0x60) spill(28);
        push(bytes);
        c.set(6, c.u16(today + 2));
    }

    bool firstSeason() {
        c.compare_logical(0, c.r(6), 2001);
        return c.r(6) == 2001;
    }

    void positional(Word back) { owned<try_modern_nation_awards>(0x104449c0, back); }

    void ranked(Word slot, Word category, Word back) {
        constexpr Word any = Word(-1);
        c.set({{5, any}, {0, category}});
        c.put32(c.sp() + 0x38, any);
        c.set({{3, group.address}, {4, today}});
        if (slot) c.set(6, c.r(28));
        else c.set(7, any);
        c.put32(c.sp() + 0x3c, category);
        if (slot) c.set(7, any);
        c.set({{8, any}, {9, any}});
        if (!slot) c.set(10, any);
        c.put32(c.sp() + 0x40, any);
        if (slot) c.set(10, any);
        c.set(5, c.u32(group.awards()));
        if (!slot) c.set(6, c.u32(c.r(31)));
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        if (!slot) c.set(6, c.u32(c.r(6) + 16));
        owned<try_modern_nation_awards>(0x10444580, back);
    }

    void regional(Word slot, Int continent, Word back) {
        c.set(5, c.u32(group.awards()));
        c.set(3, group.address);
        c.set(7, c.toc(continent));
        c.set(4, today);
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        c.set(6, c.r(28));
        c.set(7, c.u32(c.r(7)));
        c.set({{8, 0}, {9, 1}, {10, 0}});
        positional(back);
    }
};

inline void publishWorldCup(State& s, Port* port) {
    Publication f(s, 0x1044c9e0, port);
    auto& c = f.c;
    f.start(0x60, -0x7bc0);
    // The rotate and subtract sequence computes the signed remainder.
    // Preserve its sign input in r3 also for pre-1998 non-Cup years.
    const Int years = Int(c.r(6)) - 1998;
    c.set(3, years < 0);
    c.set(0, Word(years % 4));
    f.record(c.r(0));
    if (!c.r(0) && f.onDate(0x40, 0x38, 0x1044ca38, {13, 6, 0})) {
        c.set(6, c.u32(f.group.awards()));
        c.set(3, f.group.address);
        c.set(4, c.u32(c.r(31)));
        c.set(5, f.today);
        c.set(6, c.u32(c.r(6)));
        c.set({{7, Word(-1)}, {8, 0}, {9, 2}});
        f.owned<try_modern_nation_awards>(0x104455b0, 0x1044ca9c);
        c.set(5, c.u32(f.group.awards()));
        c.set(3, f.group.address);
        c.set(4, c.u32(c.r(31)));
        c.set(5, c.u32(c.r(5) + 4));
        f.owned<try_modern_nation_awards>(0x104462b0, 0x1044cab0);
    }
    f.restore<29>(0x60);
}

inline void publishEurope(State& s, Port* port) {
    Publication f(s, 0x105e5080, port);
    auto& c = f.c;
    f.start(0x70, -0x7a70, true);
    if (!f.firstSeason() && f.onDate(0x40, 0x38, 0x105e50c8, {16, 5})) {
        const Word list = c.sp() + 0x48;
        c.set(3, list);
        f.owned<try_modern_utility_object>(0x10738c00, 0x105e5110);
        // All four position masks share one temporary list and one
        // annual ratings object. The European ID is read on each call.
        constexpr Word masks[] = {1, 6, 56, 64};
        c.set(6, c.toc(-0x7bb4));
        c.set(3, f.group.address);
        c.set(5, c.u32(f.group.awards()));
        c.set(4, f.today);
        c.set(6, c.u32(c.r(6)));
        c.set(10, list);
        c.set(5, c.u32(c.r(5)));
        c.set(8, masks[0]);
        c.set(28, c.u32(c.r(6) + 16));
        c.set(9, 1);
        c.set(7, c.u32(c.r(29)));
        c.set(6, c.r(28));
        f.positional(0x105e5144);
        for (Word i = 1; i < 4; ++i) {
            c.set(5, c.u32(f.group.awards()));
            c.set(3, f.group.address);
            c.set(7, c.u32(c.r(29)));
            c.set(4, f.today);
            c.set(5, c.u32(Group::slot(c.r(5), i)));
            c.set({{6, c.r(28)}, {10, list}, {8, masks[i]}, {9, 1}});
            f.positional(0x105e5144 + 0x28 * i);
        }
        c.set({{3, list}, {4, Word(-1)}});
        f.owned<try_modern_utility_object>(0x10738c20, 0x105e51c8);
    }
    f.restore<28>(0x70);
}

inline void publishLegacy(State& s, Port* port) {
    Publication f(s, 0x106b3070, port);
    auto& c = f.c;
    f.start(0x90, -0x7bb4);
    if (!f.firstSeason()) {
        if (f.onDate(0x70, 0x58, 0x106b30b8, {6, 4})) f.ranked(0, 2, 0x106b3138);
        c.set(6, c.u16(f.today + 2));
        if (f.onDate(0x68, 0x50, 0x106b3150, {6, 5})) {
            c.set(6, c.u32(c.r(31)));
            c.set(3, f.group.address);
            c.set(5, c.u32(f.group.awards()));
            c.set(4, f.today);
            c.set(28, c.u32(c.r(6) + 16));
            c.set(5, c.u32(c.r(5)));
            f.owned<try_modern_nation_awards>(0x10444e80, 0x106b31ac);
            f.ranked(1, 3, 0x106b31e8);
        }
        c.set(6, c.u16(f.today + 2));
        if (f.onDate(0x60, 0x48, 0x106b3200, {16, 5})) {
            c.set(7, c.u32(c.r(31)));
            c.set(3, f.group.address);
            c.set(5, c.u32(f.group.awards()));
            c.set(4, f.today);
            c.set(6, c.toc(-0x7974));
            c.set(8, 0);
            c.set(28, c.u32(c.r(7) + 16));
            c.set(9, 1);
            c.set(5, c.u32(c.r(5) + 8));
            c.set(10, 0);
            c.set(7, c.u32(c.r(6)));
            c.set(6, c.r(28));
            f.positional(0x106b3274);
            f.regional(3, -0x7a70, 0x106b32a0);
            f.regional(4, -0x6b9c, 0x106b32cc);
        }
    }
    f.restore<28>(0x90);
}
} // namespace cm::aot::tournament_awards

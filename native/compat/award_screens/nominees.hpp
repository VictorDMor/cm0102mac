#pragma once
#include "results.hpp"

namespace cm::aot::award_screens {

// The list and the ballot share the background choice, title colours
// and Back/Next navigation. The award and the competition can supply
// different backgrounds. Keep both attempts and the conditional fallback.
struct Builder : Results {
    using Results::Results;
    Award current{};

    void background(Word back) {
        c.set(3, c.u32(current.subject()));
        if (!flag(invoke<0x10713400>(back, {c.r(3), 0, 1}))) {
            c.set(3, c.u32(current.competition()));
            if (present(c.r(3))) {
                invoke<0x10713260>(back + 32, {c.r(3), 0, 0});
                return;
            }
        }
        c.set(3, c.u32(current.subject()));
        invoke<0x10713400>(back + 52, {c.r(3), 0, 0});
    }

    void worldColours(Word pair, Word back) {
        load(3, -0x7bc0);
        c.set(4, pair + 2);
        load(6, -0x7bbc);
        c.set(5, pair);
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.u32(c.r(6)));
        c.set(0, c.r(0) * 108);
        c.set(3, c.r(3) + c.r(0));
        invoke<0x100c7bc0>(back);
    }
    void arrows(unsigned slot, Word back) {
        const Word previous = invoke<0x1073ea20>(back, {manager.base});
        c.set(0, !std::int8_t(previous));
        const Word canGoBack = keep(slot, c.r(0));
        const Word next = invoke<0x1073eb00>(back + 28, {manager.base, 0});
        c.set(0, !std::int8_t(next));
        invoke<0x1074b0a0>(back + 52, {c.r(0), canGoBack});
    }
};

struct Nominees : Builder {
    using Builder::Builder;

    void title() {
        background(0x1000274c);
        const Word pair = c.sp() + 0x4c;
        load(3, -0x7bb4);
        c.set(0, c.u32(current.category()));
        c.set(4, c.u32(c.r(3)));
        c.set(3, c.u32(current.competition()));
        c.set(0, c.r(0) * 4);
        c.set(4, c.u32(c.r(4) + 8));
        const bool competition = present(c.r(3));
        const AwardGroup group{keep(4, c.u32(c.r(4) + c.r(0)))};
        if (competition) {
            invoke<0x100c7bc0>(0x100027b0, {c.r(3), pair + 2, pair});
        } else {
            c.set(0, c.u8(group.scope()));
            c.compare(0, Int(c.r(0)), 1);
            if (c.r(0) == 1) {
                const Word side = invoke<0x100c76c0>(0x100027c8, {c.u32(group.nation())});
                invoke<0x100c7a50>(0x100027d8, {side, 1, pair + 2, pair});
            } else worldColours(pair, 0x10002800);
        }
        c.set(6, c.u32(current.subject()));
        c.set(3, manager.base);
        c.set(4, c.u16(pair));
        c.set(5, c.u16(pair + 2));
        c.set(6, c.r(6) + 48);
        invoke<0x10744250>(0x10002818);
        invoke<0x102a1070>(0x10002824, {4, 0});
        invoke<0x10727890>(0x10002830, {message, pool + 0x7b});
        invoke<0x107442f0>(0x1000283c, {manager.base, message});
    }

    Word grid() {
        const Word height = invoke<0x1076d470>(0x10002844, {3});
        c.set({{0, 374}, {4, 0}});
        c.set(5, lines(c.r(0), height, 0x1000284c));
        c.put32(c.sp() + 0x38, 0);
        c.set(0, 2);
        c.put32(c.sp() + 0x3c, 2);
        c.set({{3, Word(-1)}, {0, manager.base + 36}});
        c.put32(c.sp() + 0x40, 0);
        c.set({{10, c.r(5) & 255}, {21, manager.active()}, {9, c.sp() + 0x50}});
        c.put32(c.sp() + 0x44, Word(-1));
        c.set({{4, 110}, {5, 145}, {6, 780}});
        c.put32(c.sp() + 0x11c, c.r(0));
        c.set(7, 535);
        c.set(0, c.i16(manager.active()));
        c.set(8, 3);
        c.set(3, c.u32(c.sp() + 0x11c));
        c.set(0, c.r(0) * 0x2c0);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        return invoke<0x107198c0>(0x100028a4);
    }

    Word ballot(bool recheck) {
        c.set(0, c.i16(c.r(21)));
        if (recheck) c.set(3, c.u32(current.shortlist()));
        c.set(4, c.r(0) * 0x2c0);
        c.set(0, c.r(4) + 4);
        c.set(4, c.u32(manager.base + c.r(0)));
        const Word value = invoke<0x10439c10>(recheck ? 0x1000299c : 0x10002910);
        return keep(0, std::int16_t(value));
    }

    Word colour(Word club, Word sourceIndex) {
        const Word votedFor = ballot(false);
        c.compare(0, Int(sourceIndex), Int(votedFor));
        if (sourceIndex == votedFor) return c.u16(c.r(13));
        if (present(club) && flag(invoke<0x1014c2e0>(0x10002944, {club, 0, 1, 0, 0}))) return c.u16(accent);
        return c.u16(ordinary);
    }

    void candidate(Word table, Word row, Word sourceIndex, Word entry, Word staffId) {
        const Word clubId = keep(0, c.u32(entry + 4));
        const Word offset = keep(4, staffId * 112);
        const Word people = keep(5, c.u32(staff));
        c.compare(0, Int(clubId), -1);
        const Word person = keep(16, people + offset);
        Word club = 0;
        if (Int(clubId) >= 0) {
            const Word clubOffset = keep(0, clubId * 584);
            club = keep(4, c.u32(clubs)) + clubOffset;
        }
        c.set(15, club);
        const Word ink = keep(19, colour(club, sourceIndex));
        invoke<0x100caeb0>(0x1000296c, {person, c.sp() + 0x54, 200, 1});
        invoke<0x1077b720>(0x1000297c, {message, pool + 0x92, c.sp() + 0x54});

        // Check the live ballot again before offering a vote. Without
        // an open ballot the same label simply links to the person.
        bool selectable = false;
        if (flag(c.r(20))) {
            const auto selection = ballot(true);
            c.compare(0, Int(selection), -1);
            selectable = selection == Word(-1);
        }
        link(table, 0, row, 1, 3, message, selectable ? 1 : 2007, person, ink,
             selectable ? 0x100029e0 : 0x10002a1c);
        if (present(club)) {
            c.set(4, c.u16(accent));
            link(table, 1, row, 1, 2, club + 545, 2005, club, c.r(4), 0x10002a64);
        }
        c.set(3, c.u32(person + 12));
        if (present(c.r(3))) {
            const Word side = invoke<0x100c76c0>(0x10002a74);
            c.set(5, c.u16(c.r(24)));
            c.set({{0, 2005}, {4, table}, {6, row}});
            c.put32(c.sp() + 0x38, c.r(5));
            c.set({{5, 2}, {7, 1}, {8, 0}});
            c.set(11, c.u32(person + 12));
            c.set({{9, 1}, {10, 2}, {11, c.r(11) + 225}});
            c.put32(c.sp() + 0x3c, c.r(11));
            c.put32(c.sp() + 0x40, 2005);
            c.put32(c.sp() + 0x44, side);
            invoke<0x107444e0>(0x10002ab8, {manager.base});
        }
    }

    void rows(Word table) {
        // A missing candidate leaves a gap in the ballot but no visible row.
        Word row = 0;
        c.set(23, table);
        for (Word sourceIndex = 0;; ++sourceIndex) {
            const Word offset = sourceIndex * 16;
            c.set({{18, row}, {17, sourceIndex}, {22, offset}});
            const Word list = keep(3, c.u32(current.shortlist()));
            const Word count = keep(0, c.i16(list + 4));
            c.compare(0, Int(sourceIndex), Int(count));
            if (Int(sourceIndex) >= Int(count)) break;
            const Word entries = keep(0, c.u32(list));
            const Word entry = keep(5, entries + offset);
            const Word staffId = keep(4, c.u32(entry));
            c.compare(0, Int(staffId), -1);
            if (Int(staffId) < 0) continue;
            candidate(table, row, sourceIndex, entry, staffId);
            ++row;
        }
    }

    void button(Word column, Word action, Word back) {
        c.set(4, c.u16(ordinary));
        c.set({{8, action}, {0, 0}, {3, manager.base}});
        c.put32(c.sp() + 0x38, c.r(4));
        c.set({{4, c.r(13)}, {5, column}, {6, 0}});
        c.put32(c.sp() + 0x3c, message);
        c.set({{7, 48}, {9, 12}, {10, 3}});
        c.put32(c.sp() + 0x40, action);
        load(8, -0x7bc4);
        c.put32(c.sp() + 0x44, 0);
        c.set(8, c.u16(c.r(8)));
        invoke<0x107444e0>(back);
    }
    void footer() {
        c.set({{8, 0}, {3, 1}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{0, Word(-1)}, {9, c.sp() + 0x48}, {4, 100}});
        c.put32(c.sp() + 0x3c, 1);
        c.set(5, 555);
        c.set(3, c.u32(c.sp() + 0x11c));
        c.set(6, 790);
        c.put32(c.sp() + 0x40, 0);
        c.set({{7, 590}, {8, 2}, {10, 1}});
        c.put32(c.sp() + 0x44, Word(-1));
        c.set(0, c.i16(c.r(21)));
        c.set(0, c.r(0) * 0x2c0);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        c.set(13, invoke<0x107198c0>(0x10002b28));
        invoke<0x10727890>(0x10002b38, {message, pool + 0xd0});
        button(0, 2, 0x10002b7c);
        invoke<0x10727890>(0x10002b88, {message, pool + 0xd5});
        if (!flag(invoke<0x1073ea20>(0x10002b90, {manager.base}))) button(1, Word(-3), 0x10002bdc);
        else {
            c.set(0, c.u16(ordinary));
            c.set(3, manager.base);
            load(8, -0x7bc4);
            c.set(4, c.r(13));
            c.put32(c.sp() + 0x38, c.r(0));
            c.set({{5, 1}, {6, 0}, {7, 48}});
            c.put32(c.sp() + 0x3c, message);
            c.set({{9, 44}, {10, 3}});
            c.set(8, c.u16(c.r(8)));
            invoke<0x107445a0>(0x10002c14);
        }
    }
};

inline void buildNominees(State& s, Port* port) {
    Nominees f(s, 0x100026d0, port);
    auto& c = f.c;
    f.save<13>();
    f.manager.base = f.load(29, -0x7bb0);
    c.set(4, 0);
    f.load(24, -0x7bf4);
    f.clubs = f.load(25, -0x7be8);
    f.staff = f.load(14, -0x7be0);
    f.load(13, -0x7bd8);
    f.accent = f.load(26, -0x7bd0);
    f.ordinary = f.load(27, -0x7bc8);
    f.message = f.load(28, -0x7bb8);
    f.pool = f.load(30, -0x5a10);
    f.push(0x170);
    c.set(3, c.u16(c.r(2) - 0x3b0c));
    c.set(5, c.u8(c.r(2) - 0x3b0a));
    c.set(0, c.u16(c.r(2) - 0x3b08));
    c.put16(c.sp() + 0x50, c.r(3));
    c.set(3, f.manager.base);
    c.put8(c.sp() + 0x52, c.r(5));
    c.put16(c.sp() + 0x48, c.r(0));
    f.current = Award{f.keep(31, f.invoke<0x1073ef70>(0x10002728))};
    c.set(20, std::int8_t(f.invoke<0x1073ef70>(0x10002738, {f.manager.base, 1})));
    f.title();
    f.rows(f.grid());
    if (f.flag(c.r(20))) f.footer();
    else f.arrows(13, 0x10002c20);
    f.finish<13>(0x170, c.r(3));
}
} // namespace cm::aot::award_screens

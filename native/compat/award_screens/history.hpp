#pragma once
#include "annual.hpp"
#include "menu.hpp"

namespace cm::aot::award_screens {
struct History : Menu {
    using Menu::Menu;
    Word matching{};
    Word top() const { return c.sp() + 0x70; }
    Word bottom() const { return c.sp() + 0x6c; }
    void title() {
        background(0x100001d0);
        load(3, -0x7bb4);
        c.set(0, c.u32(current.category()));
        c.set(3, c.u32(c.r(3)));
        c.set(6, c.u32(current.competition()));
        c.set(0, c.r(0) * 4);
        c.set(3, c.u32(c.r(3) + 8));
        const bool competition = present(c.r(6));
        group.base = keep(21, c.u32(c.r(3) + c.r(0)));
        const auto pair = c.sp() + 0x68;
        if (competition) {
            c.set(5, c.u8(c.r(6) + 103));
            c.set(7, c.r(6) + 77);
            const Word gender = std::int8_t(c.r(5));
            invoke<0x10727890>(0x10000244, {message, pool + 0x25, gender, gender});
            c.set(3, c.u32(current.competition()));
            invoke<0x100c7bc0>(0x10000254, {c.r(3), pair + 2, pair});
        } else {
            c.set(0, c.u8(group.scope()));
            c.compare(0, Int(c.r(0)), 1);
            if (c.r(0) == 1) {
                c.set(3, c.u32(group.nation()));
                invoke<0x10168a00>(0x10000278, {c.r(3), c.sp() + 0x74, 100, 16});
                invoke<0x10727890>(0x10000290, {message, pool + 0x43, 100, 100, c.sp() + 0x74});
                const auto side = invoke<0x100c76c0>(0x10000298, {c.u32(group.nation())});
                invoke<0x100c7a50>(0x100002a8, {side, 1, pair + 2, pair});
            } else {
                invoke<0x10727890>(0x100002b8, {message, pool + 0x61});
                worldColours(pair, 0x100002dc);
            }
        }
        c.set(4, c.u16(pair));
        c.set(3, manager.base);
        c.set(5, c.u16(pair + 2));
        invoke<0x10744250>(0x100002f0, {manager.base, c.r(4), c.r(5), message});
        c.set(4, c.u16(pair));
        c.set(3, current.base);
        c.set(5, c.u16(pair + 2));
        invoke<0x10002e10>(0x10000304, {current.base, c.r(4), c.r(5), 1});
        invoke<0x102a1070>(0x10000310, {4, 0});
        c.set(4, c.u32(current.subject()));
        invoke<0x107442f0>(0x10000320, {manager.base, c.r(4) + 48});
    }

    bool countPrizes() {
        c.set({{3, 145}, {0, 535}});
        c.put32(top(), c.r(3));
        c.set({{16, 0}, {5, 0}, {4, 0}});
        c.put32(bottom(), c.r(0));
        for (Word i = 0;; ++i) {
            c.set({{4, i * 4}, {5, i}});
            const Word count = keep(0, c.i16(group.count()));
            const Word index = keep(3, std::int8_t(i));
            c.compare(0, Int(index), Int(count));
            if (Int(index) >= Int(count)) break;
            const Word list = keep(3, c.u32(group.prizes()));
            const Word competition = keep(0, c.u32(current.competition()));
            const Award entry{keep(3, c.u32(list + i * 4))};
            const Word other = keep(3, c.u32(entry.competition()));
            c.compare_logical(0, other, competition);
            if (other == competition) {
                const Word next = keep(0, matching + 1);
                matching = keep(16, std::int8_t(next));
            }
        }
        return multiple();
    }

    bool multiple() {
        c.set(0, matching);
        c.compare(0, Int(matching), 1);
        return Int(matching) > 1;
    }

    void shift(Word amount) {
        c.set(3, c.u32(top()));
        c.set(0, c.r(3) + amount);
        c.put32(top(), c.r(0));
    }

    void toolbar(bool nominees) {
        invoke<0x10727890>(nominees ? 0x100005ec : 0x10000394, {message, pool + (nominees ? 0x7b : 0x76)});
        c.set(5, c.u32(top()));
        c.set(0, 0);
        c.put32(c.sp() + 0x38, 1);
        c.set({{3, manager.base}, {7, c.r(5) + 20}, {4, nominees ? 655u : 110u}});
        if (nominees) c.set(9, 3);
        else c.set(6, 235);
        const Word colour = keep(nominees ? 10 : 9, c.u16(c.r(25)));
        c.set({{6, nominees ? 780u : 235u}, {8, 48}, {10, 12}});
        c.put32(c.sp() + 0x3c, colour);
        c.put32(c.sp() + 0x40, message);
        c.put32(c.sp() + 0x44, nominees ? 3 : 0);
        c.put32(c.sp() + 0x48, 0);
        c.set(9, c.u16(c.r(26)));
        invoke<0x10744430>(nominees ? 0x10000634 : 0x100003d8);
    }

    void prize(Award entry) {
        c.set(0, c.u32(entry.category()));
        c.compare(0, Int(c.r(0)), 1);
        const bool international = c.r(0) == 1;
        const Word label = c.sp() + 0xd8;
        c.set(4, c.u32(entry.subject()));
        invoke<0x1077dbf0>(international ? 0x1000046c : 0x10000480, {label, c.r(4) + (international ? 48 : 22)});
        c.compare_logical(0, entry.base, current.base);
        if (entry.base == current.base) append(Item::selected, label, 0, 0, c.r(30), 0x10000500);
        else append(Item::other, label, 2, entry.base, c.r(30), 0x10000580);
    }

    void prizeMenu() {
        toolbar(false);
        c.set({{4, 0}, {0, 304}});
        c.put32(c.sp() + 0x38, 0);
        c.set({{18, manager.active()}, {5, 0}});
        c.put32(c.sp() + 0x3c, 304);
        c.set({{6, 0}, {7, 0}, {8, 0}});
        c.set(0, c.u16(fill));
        c.set({{9, 0}, {10, 0}});
        c.put32(c.sp() + 0x40, c.r(0));
        c.put32(c.sp() + 0x44, c.r(3));
        c.set(0, c.i16(manager.active()));
        c.set(0, c.r(0) * 0x2c0);
        c.set(3, manager.base + c.r(0));
        c.set(3, c.u32(c.r(3) + 36));
        const Word grid = invoke<0x107198c0>(0x10000428);
        c.set(30, grid);
        for (Word i = 0;; ++i) {
            c.set({{17, i}, {19, i * 4}});
            const Word count = keep(0, c.i16(group.count()));
            const Word index = keep(3, std::int8_t(i));
            c.compare(0, Int(index), Int(count));
            if (Int(index) >= Int(count)) break;
            const Word list = keep(3, c.u32(group.prizes()));
            const Word competition = keep(0, c.u32(current.competition()));
            const Award entry{keep(20, c.u32(list + i * 4))};
            const Word other = keep(3, c.u32(entry.competition()));
            c.compare_logical(0, other, competition);
            if (other == competition) prize(entry);
        }
        shift(25);
    }

    void shortlist() {
        c.set(0, c.u8(current.kind()));
        c.compare(0, Int(c.r(0)), 1);
        if (c.r(0) != 1) return;
        c.set(3, c.u32(current.shortlist()));
        if (!present(c.r(3))) return;
        c.set(0, c.i16(c.r(3) + 4));
        c.compare(0, Int(c.r(0)), 0);
        if (!c.r(0)) return;
        // The selector and nominee button occupy the same strip.
        if (multiple()) shift(Word(-25));
        toolbar(true);
        shift(25);
    }

    void body() {
        c.set({{3, group.base}, {4, current.base}});
        c.set(12, c.u32(group.base));
        c.set(12, c.u32(c.r(12) + 24));
        invoke<0x10781320>(0x10000654);
        c.set(2, c.u32(c.sp() + 20));
        c.set(3, c.u8(current.kind()));
        const auto kind = keep(0, std::int8_t(c.r(3)));
        c.compare(0, Int(kind), 1);
        if (kind == 1) invoke<0x10000710>(0x10000674, {top(), bottom()});
        else {
            c.compare(0, Int(kind), 2);
            if (kind == 2) invoke<0x100011d0>(0x1000068c, {top(), bottom()});
            else {
                record(kind);
                if (!kind) invoke<0x10001500>(0x100006a4, {top(), bottom()});
            }
        }
        arrows(16, 0x100006ac);
    }
};

inline void buildHistory(State& s, Port* port) {
    History f(s, 0x10000180, port);
    auto& c = f.c;
    f.save<15>();
    f.manager.base = f.load(28, -0x7bb0);
    c.set(4, 0);
    f.shadow = f.load(22, -0x7bd4);
    f.accent = f.load(23, -0x7bd0);
    f.fill = f.load(24, -0x7bcc);
    f.load(25, -0x7bc8);
    f.load(26, -0x7bc4);
    f.message = f.load(27, -0x7bb8);
    f.pool = f.load(29, -0x5a10);
    f.push(0x1f0);
    f.current = Award{f.keep(31, f.invoke<0x1073ef70>(0x100001bc, {f.manager.base, 0}))};
    f.title();
    if (f.countPrizes()) f.prizeMenu();
    f.shortlist();
    f.body();
    f.finish<15>(0x1f0, c.r(3));
}
} // namespace cm::aot::award_screens

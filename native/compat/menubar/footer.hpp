#pragma once
#include "pane.hpp"

namespace cm::aot::menubar {
struct Footer : Pane {
    using Pane::Pane;
    bool option(Word bit) {
        const Word address = load(3, -0x7ac8);
        c.set(3, c.u32(address));
        const Word masked = keep(0, c.u32(c.r(3) + 4) & bit);
        record(masked);
        return masked != 0;
    }

    // The bottom control is allocated even when there is nothing to show.
    // The font, payload and the saved counters depend on the notification.
    void bottom(Word type, Word back, Word command) {
        const bool highlight = option(0x20000);
        const bool notice = type == 1 || type == 2;
        if (!highlight) back += notice ? 128 : type ? 124 : 120;
        const Word top = back - (notice ? 80 : type ? 76 : 72);
        const Word fill = keep(type ? 8 : 15, c.u16(c.r(23)));
        if (notice) c.set({{13, 1}, {3, 12}, {12, 0}});
        else if (type) c.set({{16, 1}, {12, 12}, {11, 0}});
        else c.set({{13, 1}, {12, 12}, {11, pool() + 0x2a1}});
        put(56, 1);
        c.set(notice ? 11 : 3, command);
        c.set({{0, ~0u}, {4, highlight ? 0x802u : 2u}});
        put(60, fill);
        c.set(5, 10);
        size(top, 6, 550);
        c.set(7, 80);
        put(64, fill);
        size(top + 12, 8, 590);
        c.set({{9, 0}, {10, 0}});
        put(68, 12);
        if (notice) load(3, -0x7a74);
        put(72, 1);
        if (notice) put(76, keep(3, c.u16(c.r(3))));
        else if (type) put(76, keep(12, c.u16(c.r(26))));
        else put(76, fill);
        content(type ? text() : c.r(11), command, 0, -1);
        c.put16(current() + 222, invoke<0x10719740>(back, {page()}));
        if (notice) c.set({{3, type}, {0, 0}});
        else c.set(0, type);
        c.put8(current() + 224, type);
        c.put32(current() + 228, type == 3 ? c.r(13) : 0);
        c.put32(current() + 232, type == 3 ? c.r(15) : 0);
    }
    bool unread() {
        const Word i = keep(0, c.i16(active()));
        const Word local = keep(13, directory() + 20);
        const Word offset = keep(4, i * 704);
        if (!equal(keep(0, c.i16(local + offset)), 0)) return false;
        const Word news = keep(3, c.u32(load(3, -0x7bf0)));
        if (!present(news)) return false;
        c.set(4, c.u32(people() + offset));
        const Int count = invoke<0x102cd440>(0x102a4b10, {news, c.r(4), 0});
        c.compare(0, count, 0);
        return count > 0 && !mode(3);
    }
    bool pendingChat() {
        const Word person = keep(4, c.u32(people() + selected(5)));
        if (!present(person)) return false;
        const Word count = load(3, -0x7be4);
        const Word id = keep(0, c.u32(person));
        c.set(3, c.u32(count));
        const Word flags = load(4, -0x63b8);
        c.set(3, id - c.r(3));
        c.set(0, std::int16_t(c.r(3) + 16));
        return flag(keep(0, c.u8(flags + c.r(0)))) && !mode(3);
    }
    void alerts() {
        if (unread()) {
            format(0x102a4b30, 0x4e7);
            return bottom(1, 0x102a4bbc, 0x3e9);
        }
        if (pendingChat()) {
            format(0x102a4cac, 0x4f5);
            return bottom(2, 0x102a4d38, 0x421);
        }
        if (equal(keep(0, c.i16(c.r(13) + c.r(5))), 0)) {
            const Int count = keep(13, invoke<0x103556e0>(0x102a4de8, {1}));
            record(count);
            if (count > 0 && !mode(3)) {
                const Word other = keep(15, invoke<0x103556e0>(0x102a4e04, {0}));
                if (equal(other, 2)) format(0x102a4e1c, 0x502);
                else invoke<0x10727890>(0x102a4e34, {text(), pool() + 0x511, Word(count), other});
                return bottom(3, 0x102a4ebc, 0x3fc);
            }
        }
        bottom(0, 0x102a4fd4, 0);
    }
    void timers() {
        if (present(current())) alerts();
        if (present(keep(0, c.u32(people() + selected()))) &&
            flag(invoke<0x10147e70>(0x102a5084, {manager(), 0}))) {
            const Word now = invoke<0x10746a30>(0x102a5090);
            c.set(4, now);
            invoke<0x10148d50>(0x102a50a4, {manager(), now, 0});
        }
        if (present(current()) && equal(keep(0, c.u32(current() + 12)), 0))
            c.put32(current() + 12, keep(0, invoke<0x10746a30>(0x102a50bc) + 1000));
    }
    void team(Word offset, Word back) {
        nextRow(0x4be);
        const Word side = keep(6, c.u32(c.r(17) + offset));
        c.set(5, c.u8(side + 571));
        c.set(7, side + 545);
        c.set(5, std::int8_t(c.r(5)));
        c.set(6, c.r(5));
        invoke<0x10727890>(back);
    }
    Word heading(Word back, Word type = 130, Word style = 12, Word kind = 0x1021, unsigned color = 25) {
        c.set({{0, kind}, {10, 0}});
        put(56, kind);
        c.set({{3, style}, {0, 1}, {4, type}});
        put(60, 0);
        clearBounds();
        put(64, 0);
        put(68, style);
        if (color == 3) load(3, -0x7bd8);
        put(72, 1);
        put(76, keep(0, c.u16(c.r(color))));
        content(text(), 0, 0, panel());
        return rowControl(back);
    }
    void match() {
        c.set(17, c.u32(current() + 236));
        c.set({{0, 0}, {3, text()}, {4, pool() + 0xd5}});
        c.set(5, c.u32(c.r(17) + 96));
        put(112, 0);
        invoke<0x1077b720>(0x102a4774, {text(), pool() + 0xd5, Word(c.i16(c.r(5) + 78))});
        label(0x102a47a4, 26, 0x1061, 12, 5);
        arrows(0x102a47f8, 16);
        nextLabel(0x102a495c, 0x4b7);
        heading(0x102a49c8, 1, 12, 0x1061);
        team(32, 0x102a49f4);
        label(0x102a4a24, 25);
        team(36, 0x102a4a50);
        label(0x102a4a88, 25, 0x1021, 44, 1, true);
        format(0x102a4a94, 0x4d6);
        label(0x102a4acc, 25, 0x1021, 44, 1, true);
        remember();
    }
};
} // namespace cm::aot::menubar

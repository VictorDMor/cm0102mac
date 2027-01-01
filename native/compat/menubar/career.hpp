#pragma once
#include "footer.hpp"

namespace cm::aot::menubar {
struct Career : Footer {
    using Footer::Footer;
    Word matchView() const { return c.r(16); }
    bool progress() {
        if (!equal(keep(0, c.u8(current() + 8)), 1)) return false;
        const Word live = keep(5, c.u32(c.r(31)));
        if (!present(live)) return false;
        const Word total = keep(6, c.u32(live + 36));
        if (!equal(total, 0)) {
            c.set(3, c.u32(live + 40));
            c.set(3, c.r(3) * 100);
            c.set(4, divide_signed<4>(c.r(3), total));
        }
        // The zero-total path keeps the previous fourth argument. The
        // actual label below uses a fresh read and prints zero instead.
        const Int percent = keep(3, std::int8_t(c.r(4)));
        c.compare(0, percent, 100);
        if (percent >= 100) return false;
        c.set(3, c.u8(load(3, -0x6430)));
        c.set(3, std::int8_t(c.r(3)));
        record(c.r(3));
        if (!c.r(3)) return false;
        c.compare(0, total, 0);
        c.set({{3, text()}, {4, pool() + 92}});
        if (total) {
            c.set(0, c.u32(live + 40));
            c.set(0, c.r(0) * 100);
            c.set(0, divide_signed<4>(c.r(0), total));
        } else c.set(0, 0);
        c.set(5, std::int8_t(c.r(0)));
        invoke<0x10727890>(0x102a1750);
        return true;
    }
    void dateLine() {
        c.set(16, c.u32(current() + 236));
        put(112, keep(4, 0));
        Word back;
        if (progress()) back = 0x102a1780;
        else if ((equal(keep(0, std::int8_t(c.r(0))), 1) || option(0x10000)) && present(matchView())) {
            const Word away = keep(5, c.u32(matchView() + 36));
            c.set(3, text());
            const Word home = keep(6, c.u32(matchView() + 32));
            c.set(4, pool() + 121);
            c.set(7, c.u8(away + 571));
            c.set(10, away + 545);
            c.set(5, c.u8(home + 571));
            c.set(9, home + 545);
            c.set(7, std::int8_t(c.r(7)));
            c.set(5, std::int8_t(c.r(5)));
            c.set({{6, c.r(5)}, {8, c.r(7)}});
            invoke<0x10727890>(0x102a17f0);
            back = 0x102a1820;
        } else {
            load(6, -0x79ec);
            c.set(4, text());
            load(3, -0x7b80);
            c.set(5, 2000);
            c.set(6, c.u8(c.r(6)));
            invoke<0x10716130>(0x102a184c);
            back = 0x102a187c;
        }
        label(back, 26, 0x1061, 12);
        c.put16(current() + 16, c.r(3));
        invoke<0x1077dbf0>(back + 16, {current() + 18, text()});
        arrows(0x102a18e0, 19);
    }
    bool available() {
        const Word line = keep(3, c.u32(row()));
        const Word live = keep(4, c.u32(c.r(31)));
        c.set(0, line + 1);
        c.compare_logical(0, live, 0);
        put(112, line + 1);
        if (!live) return false;
        const Word match = keep(3, c.u32(live + 56));
        if (!present(match)) return false;
        const Word mode = keep(0, std::int8_t(keep(0, c.u8(match + 104))));
        return !equal(mode, 2) && !equal(mode, 8) && !present(matchView());
    }
    void storeButton(Word id, Word status, bool reset = true) {
        c.put16(current() + 218, id);
        c.set(0, status);
        if (reset) c.set(4, -1);
        c.put8(current() + 220, status);
        if (reset) {
            c.set(3, directory() + selected());
            c.put32(c.r(3) + 40, -1);
        }
    }
    void leave(bool match) {
        const Word kind = match ? 0x1021 : 0x1061;
        const Word command = match ? 0x418 : 0x3e8;
        format(match ? 0x102a1a7c : 0x102a1b6c, match ? 0xa5 : 0xb3);
        c.set({{0, kind}, {11, 0}});
        put(56, kind);
        c.set({{10, 12}, {3, 1}, {0, command}});
        put(60, 0);
        c.set({{4, 2}, {5, 0}, {6, 0}});
        put(64, 0);
        c.set({{7, 0}, {8, 0}, {9, 0}});
        put(68, 12);
        put(72, 1);
        put(76, keep(3, c.u16(c.r(25))));
        content(text(), command, 0, panel());
        storeButton(rowControl(match ? 0x102a1aec : 0x102a1bdc), match ? 3 : 1);
    }
    void countdown() {
        c.set(30, c.u16(c.r(25)));
        c.set({{3, text()}, {4, pool() + 0xc7}, {31, 1}});
        invoke<0x10727890>(0x102a1c14);
        if (equal(keep(0, c.u8(current() + 220)), 3)) {
            c.set(3, selected(3) + 40);
            invoke<0x1077f900>(0x102a1c34, {directory() + c.r(3)});
        }
        if (!present(keep(0, c.u32(directory() + 0x2c64)))) return;
        const Word i = keep(0, c.i16(active()));
        const Word timers = keep(19, directory() + 40);
        if (equal(keep(0, c.u32(timers + keep(0, i * 704))), -1) || present(matchView()) ||
            flag(invoke<0x10147e70>(0x102a1c70, {manager(), 0}))) return;
        invoke<0x1077f900>(0x102a1c80, {at(108)});
        const Word slot = keep(3, c.i16(active()));
        const Word now = keep(0, c.u32(at(108)));
        const Word start = keep(3, c.u32(timers + keep(3, slot * 704)));
        const Int elapsed = keep(0, now - start);
        c.compare(0, elapsed, 5);
        c.put32(current() + 248, elapsed);
        // Expiry skips the digits, but still arms the idle handler.
        if (elapsed < 5) {
            c.s.wr<1>(guest::reg::xer_ca, Word(elapsed) <= 5);
            invoke<0x1077b720>(0x102a1cb0, {text(), pool() + 0xd5, 5u - elapsed});
            load(3, -0x7a74);
            c.set(31, 4);
            c.set(30, c.u16(c.r(3)));
        }
        c.set({{0, 1}, {3, directory()}});
        c.put8(current() + 245, 1);
        invoke<0x10740070>(0x102a1ccc);
    }
    void continueButton() {
        if (available()) return leave(true);
        if (flag(invoke<0x103557e0>(0x102a1b14)) ||
            (flag(invoke<0x1073ec00>(0x102a1b24, {directory()})) &&
             !flag(invoke<0x1073ecd0>(0x102a1b34, {directory()}))) || present(c.r(13))) {
            format(0x102a1d50, 0xc7);
            return storeButton(heading(0x102a1dbc, 1, 44), 2);
        }
        c.set(0, c.i16(active()));
        c.set(3, directory());
        c.set(0, c.r(0) * 704);
        if (flag(invoke<0x1073fdf0>(0x102a1b58, {directory(), c.u32(people() + c.r(0))}))) return leave(false);
        countdown();
        c.set({{0, 0x1021}, {10, 0}});
        put(56, 0x1021);
        c.set({{3, 12}, {0, 0x3e8}, {4, 2}});
        put(60, 0);
        clearBounds();
        put(64, 0);
        put(68, 12);
        put(72, c.r(31));
        put(76, c.r(30));
        content(text(), 0x3e8, 0, panel());
        storeButton(rowControl(0x102a1d34), 1, false);
    }
};
} // namespace cm::aot::menubar

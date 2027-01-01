#pragma once
#include "controls.hpp"

namespace cm::aot::menubar {
// A link in the current screen may change while an earlier handler is
// running. Reload the command and its payload at the original boundaries.
struct Shortcut : Controls {
    using Controls::Controls;
    Int control() const { return std::int16_t(c.r(31)); }
    Word directory() const { return c.r(30); }
    bool matches(Word screen, Int code, unsigned buffer = 4) {
        const Int selected = command(directory(), control(), screen, buffer);
        c.compare(0, selected, code);
        return selected == code;
    }
    bool active(Int code, unsigned screen = 3) {
        const Word slot = keep(3, c.i16(c.r(28)));
        c.set(0, control());
        c.compare(0, control(), -1);
        const Word offset = keep(3, slot * 704);
        const Word display = keep(screen, c.u32(c.r(29) + offset));
        return matches(display, code, screen == 3 ? 4 : 3);
    }
    bool repeat(Int code) {
        c.set(0, control());
        c.compare(0, control(), -1);
        return matches(c.r(3), code);
    }
    Word payload(unsigned destination = 3, unsigned address = 3) {
        return value(control(), c.r(3), destination, address);
    }
    bool directCompetition() {
        if (!active(0x7d0, 4)) return false;
        const Word competition = value(control(), c.r(4), 20);
        const Word id = keep(0, c.u32(competition));
        const Word table = keep(3, c.u32(c.r(26)));
        const Word offset = keep(0, id * 4);
        if (!present(keep(0, c.u32(table + offset)))) return false;
        if (flag(invoke<0x104abf40>(0x102a84c4, {c.u32(c.r(25)), competition}))) return false;
        if (flag(invoke<0x1048fa30>(0x102a84d8, {c.u32(c.r(24)), competition}))) return false;
        invoke<0x100648e0>(0x102a84f4, {competition, Word(-2), Word(-2), 0});
        return true;
    }
    void openStage(Word back, Word stage, Word group) {
        const Word table = keep(0, c.u32(c.r(23)));
        invoke<0x100648e0>(back, {table + c.r(25), stage, group, 0});
    }
    void showStage(Word stage) {
        const Word kind = keep(0, c.u8(stage + 67));
        c.compare(0, kind, 1);
        if (kind == 1) {
            c.set({{26, 0}, {21, 0}});
            for (;;) {
                const Int count = keep(0, std::int8_t(keep(0, c.u8(stage + 168))));
                c.compare(0, c.r(26), count);
                if (Int(c.r(26)) >= count) break;
                const Word id = invoke<0x104648c0>(0x102a8674, {c.r(20)});
                const Word list = keep(4, c.u32(stage + 160));
                const Word offset = keep(0, c.r(21) + 8);
                const Int code = keep(3, std::int16_t(id));
                const Int match = keep(0, c.i16(list + offset));
                c.compare(0, match, code);
                if (match == code) return openStage(0x102a86a4, c.r(22), c.r(26));
                c.set({{21, c.r(21) + 120}, {26, c.r(26) + 1}});
            }
        }
        openStage(0x102a86dc, c.r(22), -2);
    }
    bool stage() {
        if (!active(0x7e5)) return false;
        // The packed fields are read separately, even with a live observer.
        const Word first = payload(4, 4);
        c.set(22, first >> 22);
        const Word second = payload(4, 4);
        c.set(4, (second >> 11) & 2047);
        c.set(21, c.r(4));
        const Word third = payload(0);
        const Word id = c.r(22);
        c.compare(0, id, 0);
        c.set(20, keep(0, third & 2047));
        load(3, -0x7b64);
        const Int count = keep(0, c.u32(c.r(3)));
        c.compare(0, id, count);
        if (Int(id) < count) {
            const Word table = keep(3, c.u32(c.r(26)));
            c.set(26, c.u32(table + keep(0, id * 4)));
        } else c.set(26, 0);
        if (!present(c.r(26))) return false;
        c.set(3, c.u32(c.r(25)));
        c.set(4, c.u32(c.r(26) + 4));
        if (flag(invoke<0x104abf40>(0x102a860c))) return false;
        c.set(25, id * 108);
        c.set(0, c.u32(c.r(23)));
        if (flag(invoke<0x1048fa30>(0x102a8628, {c.u32(c.r(24)), c.r(0) + c.r(25)}))) return false;
        c.set(22, -1);
        for (;;) {
            const Int last = keep(0, c.u32(c.r(26) + 48));
            c.compare(0, c.r(22), last);
            if (Int(c.r(22)) > last) break;
            const Word row = keep(24, invoke<0x10450b60>(0x102a8644, {c.r(26), c.r(22)}));
            const Int code = keep(0, c.i16(row + 58));
            c.compare(0, code, c.r(21));
            if (code == Int(c.r(21))) {
                showStage(row);
                return true;
            }
            c.set(22, c.r(22) + 1);
        }
        openStage(0x102a8710, -2, -2);
        return true;
    }
    Word match() {
        const Word selected = payload(0, 4);
        c.compare(0, selected, -1);
        if (selected == Word(-1)) return 0;
        const Word fixture = payload(20);
        load(3, -0x7b4c);
        c.set({{4, fixture}, {5, at(56)}});
        if (!flag(invoke<0x1029f600>(0x102a88c8, {c.u32(c.r(3))}))) return 0;
        invoke<0x1028f070>(0x102a88d8, {fixture});
        return -4;
    }
    bool records() {
        if (!repeat(0x7d5)) return false;
        const Word club = payload(20);
        if (flag(invoke<0x100c7d00>(0x102a8958, {club}))) {
            const Word association = keep(3, c.u32(club + 44));
            if (present(association) && !present(keep(0, c.u32(association + 116)))) return false;
        }
        if (!flag(invoke<0x100c7d00>(0x102a8980, {club})) &&
            !present(keep(0, c.u32(club + 44)))) return false;
        invoke<0x1001d410>(0x102a89ac, {club, 0, 0, 0, 0});
        return true;
    }
    bool staff() {
        struct Link { Int command; Word tab, group, extra; };
        static constexpr Link links[] = {
            {0x7d7, 1, 1, 0}, {0x7e7, 1, 1, 2}, {0x7d8, 2, 1, 0}, {0x7da, 3, 1, 0},
            {0x7d9, 2, 1, 0}, {0x7db, 4, 1, 0}, {0x7dc, 1, 2, 0}, {0x7dd, 2, 2, 0},
            {0x7df, 3, 2, 0}, {0x7de, 2, 2, 0}, {0x7e0, 4, 2, 0}};
        Word back = 0x102a8b34;
        for (auto entry : links) {
            if (repeat(entry.command)) {
                invoke<0x10389660>(back, {payload(), entry.tab, entry.group, 0, entry.extra});
                return true;
            }
            back += 132;
        }
        return false;
    }
    bool toggle() {
        if (!repeat(0x7d2)) return false;
        const Word item = payload(20);
        const bool held = flag(invoke<0x101494b0>(0x102a90dc, {c.u32(c.r(27)), item, 0}));
        return flag(invoke<0x10149790>(held ? 0x102a90f4 : 0x102a9108, {c.u32(c.r(27)), held ? 0 : item, 0}));
    }
    Word route() {
        c.set(0, control());
        c.compare(0, control(), -1);
        allocate_frame(192);
        c.set(3, c.i16(directory() + index));
        const Word offset = keep(3, c.r(3) * 704);
        const Word screen = keep(3, c.u32(c.r(29) + offset));
        if (matches(screen, 0x426, 3)) invoke<0x10743eb0>(0x102a842c, {directory()});
        if (directCompetition() || stage()) return -4;
        if (active(0x7e6)) {
            invoke<0x1003b3a0>(0x102a8798, {payload(), 0, 1});
            return -4;
        }
        if (repeat(0x7d1)) {
            invoke<0x10048330>(0x102a8810, {payload(), 0});
            return -4;
        }
        if (repeat(0x7d3)) return match();
        if (records()) return -4;
        if (active(0x7d6)) {
            invoke<0x1001d410>(0x102a8a3c, {payload(), 1, 0, 0, 0});
            return -4;
        }
        if (repeat(0x7d4)) {
            invoke<0x10000070>(0x102a8ab0, {payload()});
            return -4;
        }
        if (staff()) return -4;
        if (toggle()) return -11;
        if (!active(0x7e4, 4)) return 0;
        const Word slot = value(control(), c.r(4), 0);
        invoke<0x1031ad90>(0x102a9194, {Word(std::int8_t(slot))});
        return -4;
    }
};

inline void shortcut(State& s, Port* port) {
    Shortcut f(s, 0x102a83a0, port);
    f.save<20>();
    f.load(30, -0x7bb0);
    f.c.set(31, f.c.r(3));
    f.load(23, -0x7bbc);
    f.c.set(29, f.directory() + 36);
    f.load(24, -0x7b54);
    f.load(25, -0x7b34);
    f.c.set(28, f.directory() + Controls::index);
    f.load(26, -0x7b5c);
    f.load(27, -0x7a54);
    f.save_link();
    f.finish<20>(192, f.route());
}
} // namespace cm::aot::menubar

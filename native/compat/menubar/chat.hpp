#pragma once
#include "controls.hpp"
#include "storage.hpp"

namespace cm::aot::menubar {
struct Chat : Controls {
    using Controls::Controls;
    static constexpr Word rows = 19, bytes = 104, block = rows * bytes;
    Word directory() const { return c.r(31); }
    Word palette(Word row, Word manager, unsigned first) {
        const Int author = keep(0, c.i16(row + 102));
        c.compare(0, author, -1);
        if (author == -1) return c.u16(c.r(first));
        c.compare(0, manager, author);
        return c.u16(c.r(manager == Word(author) ? first + 2 : first + 1));
    }
};

struct ChatWindow : Chat {
    using Chat::Chat;
    Word text() const { return c.r(29); }
    Word pool() const { return c.r(30); }
    void initialize() {
        if (flag(keep(0, c.u8(c.r(23))))) return;
        c.set({{18, 0}, {20, 0}});
        for (;;) {
            const Int manager = keep(0, std::int16_t(c.r(18)));
            c.compare(0, manager, Sessions::count);
            if (manager >= Int(Sessions::count)) break;
            const Word first = keep(19, c.r(22) + c.r(20));
            invoke<0x10727890>(0x102aa4f4, {first, pool() + 0x8f2});
            c.set({{5, Word(-1)}, {4, 1}});
            c.put16(first + 102, -1);
            c.set({{0, Word(manager)}, {3, 0}, {8, 1}});
            c.put16(c.r(21), 1);
            c.set(4, bytes);
            c.put8(c.r(24) + manager, 0);
            // Three batches of six blank lines follow the welcome row.
            for (Word i = 1; i < rows; i += 6) {
                c.set(0, i);
                c.compare(0, i, rows);
                const Word base = keep(6, first + c.r(4));
                c.set(4, c.r(4) + 6 * bytes);
                for (Word j = 0; j < 6; ++j) {
                    c.put8(base + j * bytes, 0);
                    if (!j) c.set(8, i + 6);
                    c.put16(base + j * bytes + 102, -1);
                }
            }
            c.set(0, rows);
            c.compare(0, rows, rows);
            c.set({{20, c.r(20) + block}, {21, c.r(21) + 2}, {18, c.r(18) + 1}});
        }
        c.set(0, 1);
        c.put8(c.r(23), 1);
    }
    void select() {
        c.set(19, directory() + index);
        const Word limit = load(4, -0x7be4);
        const Word current = keep(3, c.i16(directory() + index));
        c.set(20, directory() + 4);
        c.set(4, c.u32(limit));
        c.set(0, 0);
        c.set(3, current * 704);
        const Word person = keep(3, c.u32(c.r(20) + c.r(3)));
        const Word id = keep(3, c.u32(person));
        c.set(3, id - c.r(4));
        c.set(3, c.r(3) + 16);
        c.set(18, std::int16_t(c.r(3)));
        c.put8(c.r(24) + c.r(18), 0);
    }
    void header() {
        invoke<0x10712d00>(0x102aa5bc);
        invoke<0x102a1070>(0x102aa5c8, {4, 0});
        c.set(23, invoke<0x10355cf0>(0x102aa5cc));
        c.set(21, invoke<0x10355d30>(0x102aa5d8, {1}));
        const Word face = invoke<0x10355d30>(0x102aa5e4, {0});
        invoke<0x10744250>(0x102aa5f8, {directory(), face, c.r(21), c.r(23)});
        invoke<0x10727890>(0x102aa604, {text(), pool() + 0x90c});
        invoke<0x107442f0>(0x102aa610, {directory(), text()});
        c.set({{5, 0}, {3, 2}});
        c.put8(text(), 0);
        c.set({{0, Word(-1)}, {23, directory() + 36}, {4, 110}});
        put(56, 0);
        c.set({{5, 145}, {6, 780}, {7, 505}});
        put(60, 2);
        c.set({{8, 1}, {9, 0}, {10, rows}});
        put(64, keep(3, c.u16(c.r(25))));
        put(68, -1);
        c.set(0, c.i16(c.r(19)));
        c.set(3, c.u32(c.r(23) + keep(0, c.r(0) * 704)));
        c.set(21, invoke<0x107198c0>(0x102aa664));
        invoke<0x10727890>(0x102aa674, {text(), pool() + 0x919});
        c.set({{0, 2}, {3, directory()}});
        put(56, 2);
        c.set({{4, 110}, {5, 515}, {6, 145}});
        const Word ink = keep(0, c.u16(c.r(26)));
        c.set({{7, 535}, {8, 2}, {10, 1}});
        put(60, ink);
        put(64, text());
        c.set(9, c.u16(c.r(25)));
        invoke<0x10744390>(0x102aa6ac);
    }
    void editor() {
        const Word active = keep(0, c.i16(c.r(19)));
        c.set(3, 0);
        c.put8(text(), 0);
        const Word person = keep(24, c.u32(c.r(20) + keep(0, active * 704)));
        const Word last = keep(20, invoke<0x1077dbd0>(0x102aa6c8, {c.u32(person + 44)}));
        const Word first = invoke<0x1077dbd0>(0x102aa6d4, {c.u32(person + 40)});
        const Word paper = keep(5, c.u16(c.r(25)));
        c.set({{11, 2}, {0, last + 4}, {4, 0x10000}});
        put(56, 2);
        const Word used = keep(0, first + last + 4);
        c.set({{12, 1}, {3, 0}});
        put(60, paper);
        c.set(20, 100 - used);
        c.s.wr<1>(guest::reg::xer_ca, used <= 100);
        c.set({{0, Word(-1)}, {4, 0x10018}});
        put(64, paper);
        c.set({{5, 145}, {6, 515}, {7, 780}});
        put(68, 1);
        c.set({{8, 535}, {9, 0}, {10, 0}});
        put(72, 2);
        put(76, keep(11, c.u16(c.r(26))));
        put(80, text());
        put(84, c.r(20));
        put(88, 1);
        put(92, 0);
        put(96, -1);
        const Word selected = keep(0, c.i16(c.r(19)));
        c.set(3, c.u32(c.r(23) + keep(0, selected * 704)));
        invoke<0x10719740>(0x102aa754);
    }
    void messages() {
        c.set({{19, c.r(18) * block}, {23, 0}, {20, 0}});
        for (;;) {
            const Int i = keep(0, std::int16_t(c.r(23)));
            c.compare(0, i, rows);
            if (i >= Int(rows)) break;
            c.set(5, c.r(19) + c.r(20));
            const Word row = keep(5, c.r(22) + c.r(5));
            const Word ink = keep(0, palette(row, c.r(18), 26));
            put(56, ink);
            c.set({{3, directory()}, {4, c.r(21)}, {6, Word(i)}});
            put(60, row);
            c.set({{5, 0}, {7, 1}, {9, 1}});
            c.set(8, c.u16(c.r(25)));
            c.set(10, 2);
            const Word cell = invoke<0x107445a0>(0x102aa7c4);
            c.set(0, i);
            record(i);
            c.set(0, cell);
            if (!i) invoke<0x1073f1e0>(0x102aa7e4, {directory(), 0, Word(std::int16_t(cell)), 0});
            c.set({{20, c.r(20) + bytes}, {23, c.r(23) + 1}});
        }
        const Word left = invoke<0x1073ea20>(0x102aa800, {directory()});
        c.set(0, std::int8_t(left) == 0);
        c.set(18, c.r(0));
        const Word right = invoke<0x1073eb00>(0x102aa81c, {directory(), 0});
        c.set(0, std::int8_t(right) == 0);
        invoke<0x1074b0a0>(0x102aa834, {c.r(0), c.r(18)});
    }
};

inline void chatWindow(State& s, Port* port) {
    ChatWindow f(s, 0x102aa490, port);
    f.save<18>();
    f.load(23, -0x63dc);
    f.load(21, -0x63e4);
    f.load(22, -0x63e0);
    f.load(24, -0x63b8);
    f.load(25, -0x7bd4);
    f.load(26, -0x7bd8);
    f.load(27, -0x7bc8);
    f.load(28, -0x7bd0);
    f.load(29, -0x7bb8);
    f.load(30, -0x5150);
    f.load(31, -0x7bb0);
    f.push(160);
    f.initialize();
    f.select();
    f.header();
    f.editor();
    f.messages();
    f.finish<18>(160, f.c.r(3));
}
} // namespace cm::aot::menubar

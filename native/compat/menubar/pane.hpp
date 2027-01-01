#pragma once
#include "lists.hpp"
#include "adaptive_gui.hpp"
#include "match_debugging.hpp"

namespace cm::aot::menubar {
struct Pane : ListMenu {
    using ListMenu::ListMenu;
    Word directory() const { return c.r(29); }
    Word pool() const { return c.r(28); }
    Word text() const { return c.r(27); }
    Word panel() const { return c.r(22); }
    Word current() const { return c.r(18); }
    Word active() const { return c.r(21); }
    Word people() const { return c.r(14); }
    Word pages() const { return c.r(20); }
    Word row() const { return at(112); }
    Word selected(unsigned reg = 0) {
        const Word i = keep(0, c.i16(active()));
        return keep(reg, i * 704);
    }
    Word page() { return keep(3, c.u32(pages() + selected())); }
    Word rowControl(Word back) {
        const Word i = keep(0, c.i16(active()));
        c.set(10, c.u32(row()));
        return invoke<0x10719740>(back, {c.u32(pages() + keep(0, i * 704))});
    }
    Word manager() { return c.u32(load(3, -0x7a54)); }
    bool equal(Word value, Int expected) {
        c.compare(0, Int(value), expected);
        return Int(value) == expected;
    }
    bool mode(Int id) { return equal(keep(0, std::int8_t(c.r(15))), id); }
    void size(Word pc, unsigned reg, Word classic) {
        if (!adaptive_gui_instruction(c.s, pc)) c.set(reg, classic);
    }
    Word format(Word back, Word message) {
        return invoke<0x10727890>(back, {text(), pool() + message});
    }
    void nextRow(Word message) {
        const Word n = keep(5, c.u32(row()));
        c.set({{3, text()}, {4, pool() + message}});
        put(112, keep(0, n + 1));
    }
    void nextLabel(Word back, Word message) {
        nextRow(message);
        invoke<0x10727890>(back);
    }

    // Resolve the remembered mode before reserving the sidebar rows.
    void selectMode() {
        invoke<0x1077f900>(0x102a10cc);
        const Word link = load(0, -0x63b4);
        c.set(5, 0x423);
        load(3, -0x745c);
        c.set(4, 0x424);
        c.put32(directory() + 0x2c1c, link);
        c.set(0, c.u8(c.r(3)));
        c.put32(directory() + 0x2c20, 0x423);
        const bool ready = flag(c.r(0));
        c.put32(directory() + 0x2c24, 0x424);
        if (ready) {
            c.set(18, invoke<0x102aa3d0>(0x102a10fc, {0}));
            record(current());
            if (current()) {
                const Int id = keep(0, std::int8_t(c.r(15)));
                c.set(3, 0);
                c.compare(0, id, 4);
                c.put8(current() + 245, 0);
                if (id == 4) {
                    if (flag(keep(0, c.u8(current()))) &&
                        (!flag(invoke<0x1073eb00>(0x102a1130, {directory(), 1})) ||
                         !flag(invoke<0x1073ea20>(0x102a1140, {directory()}))))
                        c.set(15, c.u8(current()));
                    else c.set(15, 2);
                }
                return;
            }
        }
        c.set(15, 1);
    }
    void background() {
        c.set({{8, 0}, {3, 1}});
        put(56, 0);
        c.set({{0, ~0u}, {20, directory() + 36}, {4, 0}});
        put(60, 1);
        c.set({{5, 0}, {6, 89}});
        size(0x102a1188, 7, 599);
        put(64, 0);
        c.set({{8, 1}, {9, 0}, {10, 1}});
        put(68, -1);
        c.set(16, invoke<0x107198c0>(0x102a11b0, {page()}));
        const Word image = invoke<0x10746280>(0x102a11c0, {pool(), pool() + 9});
        c.set({{12, 1}, {11, 0}});
        put(56, 1);
        c.set({{0, 12}, {4, 0x400}, {5, 0}});
        put(60, 0);
        clearBounds();
        put(64, 0);
        put(68, 12);
        put(72, 1);
        put(76, 0);
        content(image, 0, 0, c.r(16));
        invoke<0x10719740>(0x102a1224, {page()});
        c.set({{9, 0}, {3, 1}});
        put(56, 0);
        c.set({{0, ~0u}, {4, 5}, {5, 10}});
        put(60, 1);
        c.set(6, 85);
        size(0x102a1244, 7, 590);
        c.set(8, 1);
        put(64, 0);
        c.set({{9, 0}, {10, 13}});
        if (debugging_sidebar_available(c.s)) c.set(10, 14);
        put(68, -1);
        c.set(22, invoke<0x107198c0>(0x102a126c, {page()}));
    }
    void label(Word back, unsigned color, Word kind = 0x1021, Word style = 44, Word font = 1,
               bool advance = false) {
        const Word ink = keep(0, c.u16(c.r(color)));
        c.set({{3, directory()}, {4, panel()}, {5, 0}});
        put(56, ink);
        c.set({{7, kind}, {8, 0}, {9, style}});
        put(60, text());
        c.set(10, font);
        const Word line = keep(6, c.u32(row()));
        if (advance) put(112, keep(0, line + 1));
        invoke<0x107445a0>(back);
    }
    void button(Word back, Word command, Word color, Word parent, Word column = 0, Word caption = 0,
                Word font = 1) {
        const Word ink = keep(4, c.u16(color));
        c.set({{6, command}, {0, 0}, {3, directory()}});
        put(56, ink);
        c.set({{4, parent}, {5, column}, {7, 0x1021}});
        put(60, caption ? caption : text());
        c.set({{8, 0}, {9, 12}, {10, font}});
        put(64, command);
        put(68, 0);
        c.set(6, c.u32(row()));
        invoke<0x107444e0>(back);
    }
    // Two columns for back and forward. The font may change between
    // the two controls, including while formatting a symbol.
    void arrows(Word base, unsigned container) {
        const Word line = keep(4, c.u32(row()));
        c.set({{11, 0}, {3, 1}, {0, ~0u}, {5, line + 1}, {4, 5}});
        put(112, line + 1);
        c.set({{5, 10}, {6, 85}});
        size(base - 48, 7, 590);
        put(56, 0);
        c.set({{8, 2}, {9, 0}, {10, 13}});
        put(60, 1);
        put(64, 0);
        put(68, -1);
        const Word group = invoke<0x107198c0>(base, {page()});
        for (Word i : {0u, 1u}) {
            const Word back = base + 32 + i * 164;
            const Word font = keep(0, c.u32(c.r(30)));
            if (!i) c.set(container, group);
            if (!equal(font, -1)) {
                invoke<0x1077b720>(back, {text(), pool() + 41, 40 + i});
                button(back + 64, -2 - i, c.r(26), group, i, text(), 0);
            } else button(back + 136, -2 - i, c.r(25), group, i, pool() + 44 + 4 * i);
        }
    }
    bool named() {
        if (!present(keep(0, c.u32(directory() + 0x2c64)))) return false;
        const Word person = keep(4, c.u32(people() + selected()));
        if (!present(person)) return false;
        for (Word offset : {40, 44}) {
            const Word name = keep(3, c.u32(person + offset));
            if (flag(keep(0, c.u8(name)))) return true;
        }
        return false;
    }
    void remember() {
        c.put8(current(), c.r(15));
        c.put32(current() + 4, c.r(13));
    }
    bool open() {
        if (!flag(keep(0, c.u8(load(3, -0x79e4))))) return false;
        if (!present(invoke<0x103554f0>(0x102a1494)) || flag(invoke<0x103557e0>(0x102a14a0))) return false;
        c.set(3, manager());
        return equal(keep(0, c.u32(c.r(3) + 8)), 0);
    }
    void home() {
        put(112, keep(0, 0));
        const Word number = invoke<0x10768810>(0x102a1288);
        invoke<0x10727890>(0x102a1298, {text(), pool() + 18, number});
        label(0x102a12c8, 26, 0x1061, 12);
        arrows(0x102a131c, 16);
        nextLabel(0x102a1480, 52);
        if (open()) button(0x102a14fc, 0x3fb, c.r(25), panel());
        else label(0x102a1530, 25);
        if (named()) {
            nextLabel(0x102a1588, 64);
            button(0x102a15cc, 0x421, load(3, -0x7bd8), panel());
        }
        nextLabel(0x102a15e4, 69);
        label(0x102a1614, 26);
        nextLabel(0x102a162c, 82);
        const Int blocked = keep(0, std::int16_t(invoke<0x10744020>(0x102a1634, {directory()})));
        record(blocked);
        if (!blocked) button(0x102a167c, 0x402, c.r(26), panel());
        else label(0x102a16b0, 26);
        if (present(current())) remember();
    }
};
} // namespace cm::aot::menubar

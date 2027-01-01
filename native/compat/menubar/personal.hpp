#pragma once
#include "popup.hpp"

namespace cm::aot::menubar {
struct Personal : Popup {
    using Popup::Popup;
    Word parent() const { return c.r(30); }
    void club() {
        const Word side = keep(17, c.u32(c.r(17) + 36));
        if (!present(side)) return;
        sideName(side, 0x1a4, 0x102a2408);
        add(0x102a247c, parent(), 0x7d5, side);
        if (flag(invoke<0x100d12d0>(0x102a2484, {side}))) {
            sideName(side, 0x1bf, 0x102a24a8);
            add(0x102a251c, parent(), 0x7d6, side);
            if (flag(invoke<0x101481d0>(0x102a252c, {manager(), 0}))) format(0x102a2540, 0x158);
            else format(0x102a2550, 0x1dd);
            add(0x102a25c4, parent(), 0x425);
        }
        const Word related = keep(17, invoke<0x100ce320>(0x102a25d4, {side, 0, 1}));
        record(related);
        if (related) {
            sideName(related, 0x1a4, 0x102a25f8);
            add(0x102a266c, parent(), 0x7d5, related);
        }
        entry(0x102a26ec, 0x1f2, 0x41f, parent());
        format(0x102a26f8, 0x203);
        restricted(0x102a2784, 0x41c, parent());
        separator(0x102a2868, parent());
    }
    Word invisible(Word command, Word back) {
        c.set({{3, 1}, {0, 0}});
        put(56, 1);
        c.set({{9, 44}, {17, pool() + 0x2a1}, {12, command}});
        put(60, 0);
        c.set({{11, ~0u}, {4, 1}, {5, 0}});
        put(64, 0);
        c.set({{6, 0}, {7, 0}, {8, 0}});
        put(68, 44);
        c.set({{9, 0}, {10, 0}});
        put(72, 1);
        put(76, keep(3, c.u16(c.r(25))));
        content(c.r(17), command, 0, -1);
        return invoke<0x10719740>(back, {page()});
    }
    void vacation() {
        if (!flag(invoke<0x10147e70>(0x102a2bfc, {manager(), 0}))) {
            format(0x102a2c10, 0x2a2);
            restricted(0x102a2c9c, 0x3ef, parent());
            if (flag(keep(0, c.u8(current() + 245)))) {
                const Word id = invisible(0x42d, 0x102a2d8c);
                invoke<0x107401e0>(0x102a2d98, {directory(), id});
            } else invoke<0x107401e0>(0x102a2da8, {directory(), ~0u});
        } else {
            const Int count = keep(0, std::int16_t(invoke<0x1073e9b0>(0x102a2db4, {directory()})));
            c.compare(0, count, 1);
            if (count <= 1) {
                const Word id = invisible(0x3f0, 0x102a2e34);
                invoke<0x107401e0>(0x102a2e40, {directory(), id});
            } else invoke<0x107401e0>(0x102a2e50, {directory(), ~0u});
        }
    }
    void recipient(Word person) {
        const Word name = at(116);
        invoke<0x100caeb0>(0x102a2f84, {person, name, 200, 1});
        c.set({{3, 16}, {0, 1}});
        put(56, 16);
        c.set({{11, name}, {12, 0}, {4, 2}});
        rowColors(c.r(24), c.r(26), c.r(23), 1, 3, 0);
        c.set(0, 0x414);
        content(name, 0x414, person, c.r(31));
        display(directory());
        invoke<0x10719740>(0x102a3000);
    }
    void recipients() {
        const Int count = invoke<0x103556e0>(0x102a2e58, {0});
        c.compare(0, count, 1);
        if (count <= 1) return;
        format(0x102a2e6c, 0x2b0);
        branch(0x102a2edc, parent());
        c.set(31, split(0x102a2f24));
        c.set(17, 0);
        do {
            const Word limit = keep(0, c.u32(load(3, -0x7be4)));
            const Word staff = keep(4, c.u32(load(3, -0x7be0)));
            const Word id = keep(3, limit - c.r(17));
            c.set(0, (id - 1) * 112);
            const Word person = keep(19, staff + c.r(0));
            if (equal(keep(0, c.u8(person + 107)), 1)) {
                const Word offset = selected(3);
                const Word self = keep(0, c.u32(directory() + keep(0, offset + 4)));
                c.compare_logical(0, person, self);
                if (person != self) recipient(person);
            }
            c.set(17, c.r(17) + 1);
            c.compare(0, c.r(17), 16);
        } while (c.r(17) < 16);
        entry(0x102a3090, 0x2be, 0x414, c.r(31), true);
    }
    void personal() {
        const Word n = keep(4, c.u32(row()));
        c.set(3, 0);
        put(112, keep(0, n + 1));
        if (equal(invoke<0x103556e0>(0x102a1df0), 0) || !present(c.r(17)) ||
            flag(invoke<0x103557e0>(0x102a1e04))) {
            format(0x102a321c, 0x2eb);
            load(3, -0x7bd8);
            label(0x102a3250, 3);
            return;
        }
        invoke<0x100caeb0>(0x102a1e20, {c.r(17), text(), 2000, 1});
        invoke<0x10746e80>(0x102a1e30, {text(), 1, 1});
        heading(0x102a1ea0, 130, 12, 0x1021, 3);
        const Word folder = split(0x102a1ee8);
        c.set(19, c.u32(c.r(17) + 32));
        c.set(30, folder);
        nation();
        club();
        entry(0x102a28e8, 0x214, 0x3e9, parent());
        entry(0x102a2968, 0x219, 0x3eb, parent());
        entry(0x102a29e8, 0x22f, 0x434, parent());
        entry(0x102a2a68, 0x24a, 0x42e, parent());
        entry(0x102a2ae8, 0x258, 0x41e, parent());
        entry(0x102a2b68, 0x268, 0x415, parent());
        entry(0x102a2bec, 0x272, 0x3ec, parent(), true);
        vacation();
        recipients();
        separator(0x102a3104, parent());
        format(0x102a3110, 0x2e4);
        restricted(0x102a319c, 0x3f2, parent());
    }
};
} // namespace cm::aot::menubar

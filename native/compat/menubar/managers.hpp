#pragma once
#include "lists.hpp"

namespace cm::aot::menubar {
struct ManagerMenu : ListMenu {
    using ListMenu::ListMenu;
    Word shared() const { return c.r(28); }
    Word pool() const { return c.r(29); }
    Word directory() const { return c.r(30); }
    void header() {
        const Word counter = c.r(21);
        const Word row = keep(5, c.u32(counter));
        c.set({{3, shared()}, {4, pool() + 0x53d}});
        c.put32(counter, keep(0, row + 1));
        invoke<0x10727890>(0x102a5160);
        c.set({{0, 0x1021}, {10, 0}});
        put(56, 0x1021);
        c.set({{9, 12}, {0, 1}});
        load(3, -0x7bd8);
        put(60, 0);
        c.set({{31, directory() + 36}, {4, 130}, {5, 0}});
        put(64, 0);
        c.set({{6, 0}, {7, 0}, {8, 0}});
        put(68, 12);
        c.set(9, 0);
        put(72, 1);
        put(76, keep(0, c.u16(c.r(3))));
        content(shared(), 0, 0, c.r(22));
        const Word manager = keep(0, c.i16(c.r(23)));
        c.set(10, c.u32(counter));
        c.set(3, c.u32(c.r(31) + keep(0, manager * 704)));
        invoke<0x10719740>(0x102a51d4);
        submenu(c.r(31), c.r(23), c.r(25), 0x102a521c, true);
        c.set(4, c.i16(at(104)));
        c.set(31, c.r(3));
        load(6, -0x63bc);
        invoke<0x10768300>(0x102a5234, {at(108), c.r(4), 4});
    }
    void label(Word person) {
        invoke<0x100caeb0>(0x102a5260, {person, at(272), 200, 1});
        Word employer = keep(3, c.u32(person + 36));
        Word shift = 0;
        if (!present(employer)) {
            employer = keep(3, c.u32(person + 32));
            if (!present(employer)) {
                invoke<0x1077dbf0>(0x102a52e4, {shared(), at(272)});
                return;
            }
            shift = 60;
        }
        invoke<0x100d0940>(0x102a5284 + shift, {employer, 0, at(172), 100, 1, 1});
        invoke<0x10727890>(0x102a5298 + shift, {shared(), pool() + 0x54b, at(272), at(172)});
    }
    void row(Word person) {
        label(person);
        const Word index = keep(0, c.i16(c.r(23)));
        const Word selected = keep(4, c.u32(c.r(19)));
        const Word manager = keep(3, directory() + keep(0, index * 704));
        const Word active = keep(0, c.u32(manager + 4));
        c.compare_logical(0, selected, active);
        if (selected == active) {
            c.set({{0, 16}, {12, 1}});
            put(56, 16);
            c.set({{11, 0}, {0, 0x3fd}, {4, 2}});
            rowColors(c.r(25), c.r(24), c.r(26), 1, 18, 12);
            content(shared(), 0x3fd, person, c.r(31));
            invoke<0x10719740>(0x102a536c, {c.u32(manager + 36)});
            return;
        }
        const bool blocked = flag(invoke<0x1073fdf0>(0x102a5378, {directory()})) && !flag(c.r(20));
        c.set({{0, 16}, {11, blocked ? 33u : 1u}});
        put(56, 16);
        c.set({{3, blocked ? 1u : 0u}, {0, blocked ? 0u : 0x3fdu}, {4, 2}});
        rowColors(c.r(25), c.r(27), c.r(24), blocked ? 33 : 1, 12, blocked ? 3 : 11);
        content(shared(), blocked ? 0 : 0x3fd, blocked ? 0 : person, c.r(31));
        display(directory());
        invoke<0x10719740>(blocked ? 0x102a547c : 0x102a5400);
    }
    void build() {
        c.set(6, c.i16(directory() + 0x2c58));
        invoke<0x1073fd00>(0x102a5130, {directory(), at(108), at(104)});
        const Int players = keep(0, c.i16(at(104)));
        c.compare(0, players, 1);
        if (players <= 1 || flag(invoke<0x103557e0>(0x102a5140))) return;
        header();
        c.set({{19, at(108)}, {22, 0}});
        for (;;) {
            const Int count = keep(0, c.i16(at(104)));
            c.compare(0, c.r(22), count);
            if (Int(c.r(22)) >= count) break;
            const Word person = keep(21, c.u32(c.r(19)));
            if (present(person)) row(person);
            c.set({{19, c.r(19) + 4}, {22, c.r(22) + 1}});
        }
    }
};

inline void managerMenu(State& s, Port* port) {
    ManagerMenu f(s, 0x102a50e0, port);
    auto& c = f.c;
    f.save<18>();
    f.load(30, -0x7bb0);
    c.set(22, c.r(3));
    f.load(24, -0x7bd4);
    c.set(21, c.r(4));
    f.load(25, -0x7bcc);
    c.set(20, c.r(5));
    f.load(26, -0x7bc8);
    c.set(23, c.r(30) + 0x2c58);
    f.load(27, -0x7bd0);
    c.set(3, c.r(30));
    f.load(28, -0x7bb8);
    f.load(29, -0x5150);
    f.push(528);
    f.build();
    f.finish<18>(528, 1);
}
} // namespace cm::aot::menubar

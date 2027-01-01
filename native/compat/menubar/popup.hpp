#pragma once
#include "career.hpp"

namespace cm::aot::menubar {
// Popup rows share a stack layout. Some reuse the manager offset that
// guarded the command. Others reload it after writing the row.
struct Popup : Career {
    using Career::Career;
    Word split(Word back) { return submenu(pages(), active(), c.r(24), back, true); }
    Word add(Word back, Word parent, Word command, Word item = 0, bool blocked = false) {
        const Word style = blocked ? 33 : 1;
        c.set({{0, 16}, {11, style}});
        put(56, 16);
        c.set({{3, Word(blocked)}, {0, command}, {4, 2}});
        rowColors(c.r(24), c.r(26), c.r(23), style, 12, blocked ? 3 : 11);
        content(text(), command, item, parent);
        return invoke<0x10719740>(back, {page()});
    }
    void entry(Word back, Word message, Word command, Word parent, bool suffix = false) {
        if (suffix) invoke<0x10727890>(back - 116, {text(), pool() + message, pool() + 0x2a1});
        else format(back - 116, message);
        add(back, parent, command);
    }
    void branch(Word back, Word parent) {
        c.set({{0, 16}, {3, 1}});
        put(56, 16);
        c.set({{0, 0}, {4, 2}});
        rowColors(c.r(24), c.r(26), c.r(23), 1, 11, 3);
        content(text(), 0, 0, parent);
        invoke<0x10719740>(back, {page()});
    }
    void separator(Word back, Word parent, bool cached = false) {
        const Word block = 0x1000010;
        if (cached) c.set({{3, 0}, {11, 1}});
        else c.set({{3, 1}, {0, 0}});
        c.set(4, block);
        put(56, block);
        c.set(4, 1);
        rowColors(c.r(24), c.r(26), c.r(23), 1, cached ? 12 : 11, cached ? 11 : 3);
        content(0, 0, 0, parent);
        invoke<0x10719740>(back, {cached ? c.u32(pages() + c.r(0)) : page()});
    }
    void restricted(Word back, Word command, Word parent, bool nation = false, bool remoteExit = false) {
        const Word offset = selected(nation ? 12 : 0);
        c.set(3, directory() + offset);
        const Word kind = keep(nation ? 0 : 3, c.i16(c.r(3) + 20));
        const bool blocked = !equal(kind, 0) || (!remoteExit && present(matchView()));
        const Word style = blocked ? 33 : 1;
        if (blocked) command = 0;
        if (nation) {
            c.set({{0, 16}, {3, style}});
            put(56, 16);
            c.set({{0, 0}, {19, blocked ? 1u : command}, {4, 2}});
            rowColors(c.r(24), c.r(26), c.r(23), style, 11, 3);
        } else {
            c.set({{3, 16}, {12, style}});
            put(56, 16);
            c.set({{11, Word(blocked)}, {3, command}, {4, 2}});
            rowColors(c.r(24), c.r(26), c.r(23), style, 17, blocked ? 11 : 12);
        }
        content(text(), command, 0, parent);
        invoke<0x10719740>(blocked ? back + 112 : back, {c.u32(pages() + offset)});
    }
    void sideName(Word side, Word message, Word back) {
        c.set(5, c.u8(side + 571));
        c.set({{3, text()}, {4, pool() + message}, {7, side + 545}});
        c.set(5, std::int8_t(c.r(5)));
        c.set(6, c.r(5));
        invoke<0x10727890>(back);
    }
    void nationRow(Word back, Word command) {
        c.set({{0, 16}, {3, 1}});
        put(56, 16);
        c.set({{0, 0}, {12, command}, {4, 2}});
        rowColors(c.r(24), c.r(26), c.r(23), 1, 11, 3);
        content(text(), command, c.r(19), c.r(30));
        invoke<0x10719740>(back, {page()});
    }
    void nation() {
        const Word side = c.r(19);
        if (!present(side)) return;
        if (!flag(invoke<0x100ce250>(0x102a1f00, {side}))) {
            sideName(side, 0xd8, 0x102a1f24);
            nationRow(0x102a1f98, 0x7d5);
            if (flag(invoke<0x100d12d0>(0x102a1fa0, {side}))) {
                sideName(side, 0xf5, 0x102a1fc4);
                nationRow(0x102a2038, 0x7d6);
            }
        }
        load(4, -0x7a64);
        const Word association = keep(3, c.u32(side + 44));
        c.set(4, c.u32(c.r(4)));
        const Word id = keep(0, c.u32(association + 104));
        const Word flags = keep(3, c.u32(c.r(4) + 56));
        if (flag(keep(0, c.u8(flags + id)))) sideName(side, 0x116, 0x102a2074);
        else sideName(side, 0x137, 0x102a2094);
        const Word team = invoke<0x100c7860>(0x102a209c, {c.u32(side + 44)});
        c.set(19, 0x7d5);
        add(0x102a2110, c.r(30), 0x7d5, team);
        if (flag(invoke<0x101484b0>(0x102a2124, {manager(), 0, at(104)})) ||
            !flag(keep(0, c.u8(at(104))))) {
            if (flag(invoke<0x101484b0>(0x102a214c, {manager(), 0, 0}))) format(0x102a2160, 0x158);
            else format(0x102a2170, 0x171);
            add(0x102a21e4, c.r(30), 0x433);
        }
        entry(0x102a2264, 0x183, 0x420, c.r(30));
        format(0x102a2270, 0x191);
        restricted(0x102a22fc, 0x41d, c.r(30), true);
        separator(0x102a23e0, c.r(30));
    }
};
} // namespace cm::aot::menubar

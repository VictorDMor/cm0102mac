#pragma once
#include "personal.hpp"

namespace cm::aot::menubar {
struct Options : Personal {
    using Personal::Personal;
    void categories() {
        nextLabel(0x102a3268, 0x2fb);
        heading(0x102a32d4);
        split(0x102a331c);
        invoke<0x102a97b0>(0x102a3324, {c.r(3), 0x7d0});
        nextLabel(0x102a333c, 0x308);
        heading(0x102a33a8);
        c.set(17, split(0x102a33f0));
        constexpr Word messages[] = {0x318, 0x320, 0x32a, 0x336, 0x33d, 0x348};
        for (Word i = 0; i < 6; ++i) {
            const Word back = 0x102a3400 + 208 * i + (i == 5 ? 4 : 0);
            if (i == 5) invoke<0x10727890>(back, {text(), pool() + messages[i], pool() + 0x2a1});
            else format(back, messages[i]);
            branch(back + 112, c.r(17));
            const Word group = split(back + 184);
            if (i == 3 || i == 4) invoke<0x102a9420>(back + 196, {group, 0x3f4 + i, 0});
            else invoke<0x102a91c0>(back + 196, {group, 0x3f4 + i, 0});
        }
    }
    void regions() {
        nextLabel(0x102a38f0, 0x36a);
        heading(0x102a395c);
        c.set(17, split(0x102a39a4));
        format(0x102a39b4, 0x36f);
        c.set({{0, 16}, {12, 1}});
        put(56, 16);
        c.set({{3, 0}, {0, 0x3fa}, {4, 2}});
        rowColors(c.r(24), c.r(26), c.r(23), 1, 11, 11);
        content(text(), 0x3fa, 1, c.r(17));
        invoke<0x10719740>(0x102a3a28, {page()});
        constexpr Word messages[] = {0x376, 0x37b, 0x386};
        for (Word index = 0; index < 3; ++index) {
            const Word back = 0x102a3a34 + 132 * index + (index == 2 ? 4 : 0);
            if (index == 2) invoke<0x10727890>(back, {text(), pool() + messages[index], pool() + 0x2a1});
            else format(back, messages[index]);
            c.set({{0, 16}, {12, 1}});
            put(56, 16);
            c.set({{11, 0}, {3, 0x3fa}, {0, index + 2}, {4, 2}});
            rowColors(c.r(24), c.r(26), c.r(23), 1, 19, 12);
            content(text(), 0x3fa, index + 2, c.r(17));
            invoke<0x10719740>(back + 120, {page()});
        }
    }
    void extra() {
        invoke<0x10746280>(0x102a3bc4, {pool() + 0x3a9, pool() + 0x2a1});
        if (!flag(invoke<0x10746340>(0x102a3bc8))) return;
        c.set(3, c.u32(load(3, -0x7ac8)));
        const Word type = keep(3, c.u8(c.r(3) + 8));
        if (flag(type) && !equal(keep(0, std::int8_t(type)), 1)) return;
        if (!equal(keep(3, c.i16(directory() + selected())), 0)) return;
        separator(0x102a3c70, c.r(17), true);
        entry(0x102a3cf0, 0x3b5, 0x429, c.r(17));
    }
    bool local() { return equal(keep(0, c.i16(directory() + selected())), 0); }
    bool free(Word back) {
        const Int busy = keep(0, std::int16_t(invoke<0x10744020>(back, {directory()})));
        record(busy);
        return !busy;
    }
    void permission(bool enabled, Word command, Word back) {
        if (enabled) add(back, c.r(16), command);
        else add(back + 120, c.r(16), 0, 0, true);
    }
    bool newPlayer() {
        if (!present(invoke<0x103554f0>(0x102a3f28)) || flag(invoke<0x103557e0>(0x102a3f34))) return false;
        c.set(3, manager());
        return equal(keep(0, c.u32(c.r(3) + 8)), 0);
    }
    void withSuffix(Word back, Word caption) {
        invoke<0x10727890>(back, {text(), pool() + caption, pool() + 0x2a1});
    }
    void options() {
        if (!present(matchView())) invoke<0x102a50e0>(0x102a3d08, {panel(), row(), 1});
        else invoke<0x102a50e0>(0x102a3d1c, {panel(), row(), 0});
        nextLabel(0x102a3d34, 0x3c5);
        heading(0x102a3da0, 130, 12, 0x1021, 26);
        c.set(16, split(0x102a3de8));
        append_debugging_sidebar(c.s);
        format(0x102a3df8, 0x3d2);
        permission(local() && !flag(invoke<0x103557e0>(0x102a3e10)) && free(0x102a3e20), 0x3fe, 0x102a3e9c);
        withSuffix(0x102a3f24, 0x3dc);
        permission(newPlayer(), 0x3fb, 0x102a3fc4);
        entry(0x102a40bc, 0x404, 0x3fc, c.r(16));
        if (named()) entry(0x102a417c, 0x40, 0x421, c.r(16));
        entry(0x102a41fc, 0x413, 0x423, c.r(16));
        entry(0x102a427c, 0x421, 0x431, c.r(16));
        entry(0x102a42fc, 0x432, 0x42a, c.r(16));
        entry(0x102a437c, 0x43f, 0x42b, c.r(16));
        entry(0x102a43fc, 0x44c, 0x42c, c.r(16));
        withSuffix(0x102a440c, 0x456);
        permission(local() && free(0x102a4428), 0x42f, 0x102a44a4);
        if (!local()) {
            format(0x102a453c, 0x47f);
            restricted(0x102a45c0, 0x402, c.r(16), false, true);
        } else {
            withSuffix(0x102a4644, 0x491);
            permission(free(0x102a464c), 0x402, 0x102a46c8);
        }
        remember();
    }
};
} // namespace cm::aot::menubar

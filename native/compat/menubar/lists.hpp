#pragma once
#include "menu.hpp"

namespace cm::aot::menubar {
struct ListMenu : Menu {
    using Menu::Menu;

    Word at(Word offset) const { return c.sp() + offset; }
    void put(Word offset, Word value) { c.put32(at(offset), value); }
    void clearBounds() { c.set({{5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}}); }

    // The active manager and display can change between two control calls.
    void display(Word directory) {
        const Word i = keep(0, c.i16(directory + 0x2c58));
        const Word offset = keep(3, i * 704);
        c.set(3, c.u32(directory + keep(0, offset + 36)));
    }
    void rowColors(Word paper, Word shade, Word ink, Word style = 1, unsigned mid = 12, unsigned last = 11) {
        const Word background = keep(8, c.u16(paper));
        c.set({{5, 0}, {6, 0}, {7, 0}});
        put(60, background);
        c.set({{8, 0}, {9, 0}, {10, 0}});
        put(64, keep(mid, c.u16(shade)));
        put(68, style);
        put(72, 1);
        put(76, keep(last, c.u16(ink)));
    }
    void content(Word text, Word command, Word item, Word parent) {
        put(80, text);
        put(84, 0);
        put(88, command);
        put(92, item);
        put(96, parent);
    }
    struct Palette { Word ink, paper, shade; };
    void choice(Word directory, Palette colors, Word pool, Word selected,
                Word command, Word item, Word parent, Word first) {
        Word text = at(116), kind = 2, back = first + 248;
        if (present(selected)) {
            invoke<0x1077b720>(first - 128, {at(316), pool + 0x82e, text});
            text = at(316);
            c.compare_logical(0, item, selected);
            kind = item == selected ? 0x2002 : 2;
            back = item == selected ? first : first + 124;
        }
        c.set({{0, 16}, {11, 1}});
        put(56, 16);
        c.set({{3, text}, {0, 0}, {4, kind}});
        rowColors(colors.paper, colors.shade, colors.ink);
        content(text, command, item, parent);
        display(directory);
        invoke<0x10719740>(back);
    }
    Word submenu(Word base, Word active, Word paper, Word back, bool preOffset = false) {
        c.set({{4, 0}, {0, 48}});
        put(56, 0);
        c.set({{5, 0}, {6, 0}});
        put(60, 48);
        c.set({{7, 0}, {8, 0}, {9, 0}});
        const Word color = keep(0, c.u16(paper));
        c.set(10, 0);
        put(64, color);
        put(68, c.r(3));
        const Word index = keep(0, c.i16(active));
        if (preOffset) c.set(3, c.u32(base + keep(0, index * 704)));
        else {
            const Word offset = keep(3, index * 704);
            c.set(3, c.u32(base + keep(0, offset + 36)));
        }
        return invoke<0x107198c0>(back);
    }
    void group(Word directory, Palette colors, Word text, Word parent, Word back) {
        c.set({{0, 16}, {3, 1}});
        put(56, 16);
        c.set({{0, 0}, {4, 2}});
        rowColors(colors.paper, colors.shade, colors.ink, 1, 11, 3);
        content(text, 0, 0, parent);
        display(directory);
        invoke<0x10719740>(back);
    }
};

inline void regions(State& s, Port* port) {
    ListMenu f(s, 0x102a91c0, port);
    auto& c = f.c;
    f.save<19>();
    c.set(21, c.r(5));
    f.load(25, -0x7524);
    f.load(24, -0x7520);
    c.set(20, c.r(4));
    f.load(26, -0x7bd4);
    c.set(19, c.r(3));
    f.load(27, -0x7bcc);
    c.set(5, 0);
    f.load(28, -0x7bd0);
    f.load(29, -0x5150);
    f.load(30, -0x7bb0);
    f.push(576);
    const Int total = f.keep(4, c.u32(c.r(25)));
    const Word order = f.keep(3, f.at(104));
    for (;;) {
        const Int index = f.keep(0, std::int8_t(c.r(5)));
        c.compare(0, index, total);
        if (index >= total) break;
        c.put8(order + index, c.r(5));
        c.set(5, c.r(5) + 1);
    }
    f.load(6, -0x5154);
    f.invoke<0x10768300>(0x102a9230, {order, c.r(4), 1});
    c.set({{31, order}, {23, 0}});
    for (;;) {
        const Int live = f.keep(0, c.u32(c.r(25)));
        const Int index = f.keep(3, std::int8_t(c.r(23)));
        c.compare(0, index, live);
        if (index >= live) break;
        c.set(0, index);
        const Word table = f.keep(3, c.u32(c.r(24)));
        const Word id = f.keep(0, c.u8(c.r(31) + index));
        const Word region = f.keep(22, table + f.keep(0, std::int8_t(id) * 200));
        f.record(region);
        if (region) {
            f.invoke<0x1077b720>(0x102a9268, {f.at(116), c.r(29) + 0x82b, region + 16});
            f.choice(c.r(30), {c.r(26), c.r(27), c.r(28)}, c.r(29), c.r(21), c.r(20), region, c.r(19), 0x102a9300);
        }
        c.set(23, c.r(23) + 1);
    }
    f.finish<19>(576, c.r(3));
}

struct NationalMenu : ListMenu {
    using ListMenu::ListMenu;
    Word groups() const { return at(104); }
    void add(Word nation) {
        invoke<0x1077b720>(0x102a94b0, {at(116), c.r(26) + 0x82b, nation + 174});
        if (!flag(keep(0, c.u8(nation + 288)))) return;
        const Int count = keep(0, std::int8_t(invoke<0x101933f0>(0x102a94c4, {groups()})));
        c.compare(0, count, 1);
        bool newGroup = false;
        if (count > 1) {
            const Int id = keep(3, std::int8_t(invoke<0x101934f0>(0x102a94dc, {groups(), nation})));
            const Int last = keep(0, std::int8_t(c.r(17)));
            c.compare(0, last, id);
            newGroup = last != id;
        }
        const Palette colors{c.r(22), c.r(23), c.r(24)};
        if (newGroup) {
            c.set(17, invoke<0x101934f0>(0x102a94f8, {groups(), nation}));
            invoke<0x10193420>(0x102a9510, {groups(), c.r(25), 2000, c.r(17)});
            c.set(20, c.r(27) + 0x2c58);
            group(c.r(27), colors, c.r(25), c.r(29), 0x102a9588);
            c.set(20, submenu(c.r(27), c.r(20), c.r(23), 0x102a95d4));
        } else {
            const Int live = keep(0, std::int8_t(invoke<0x101933f0>(0x102a95e4, {groups()})));
            c.compare(0, live, 1);
            if (live == 1) c.set(20, c.r(29));
        }
        choice(c.r(27), colors, c.r(26), c.r(31), c.r(30), nation, c.r(20), 0x102a968c);
    }
};

inline void nations(State& s, Port* port) {
    NationalMenu f(s, 0x102a9420, port);
    auto& c = f.c;
    f.save<17>();
    c.set(29, c.r(3));
    f.load(21, -0x7b44);
    f.load(22, -0x7bd4);
    c.set(30, c.r(4));
    f.load(23, -0x7bcc);
    c.set(31, c.r(5));
    f.load(24, -0x7bd0);
    c.set(17, -1);
    f.load(25, -0x7bb8);
    c.set(3, 0);
    f.load(26, -0x5150);
    f.load(27, -0x7bb0);
    f.push(592);
    c.set(0, f.invoke<0x10192f30>(0x102a9464));
    c.set(18, c.r(0));
    f.invoke<0x101932f0>(0x102a9480, {f.groups(), 0, c.r(18), 0});
    c.set({{19, 0}, {28, c.r(18)}});
    do {
        const Word id = f.keep(0, c.u8(c.r(28)));
        const Word offset = f.keep(0, std::int8_t(id) * 76);
        const Word nation = f.keep(18, c.u32(c.r(21) + offset));
        if (f.present(nation)) f.add(nation);
        c.set({{19, c.r(19) + 1}, {28, c.r(28) + 1}});
        c.compare(0, c.r(19), 34);
    } while (c.r(19) < 34);
    f.finish<17>(592, c.r(3));
}
} // namespace cm::aot::menubar

#pragma once
#include "compat/display/screen_call.hpp"
#include "adaptive_gui.hpp"

namespace cm::aot::area {
using namespace screen_objects;
constexpr compat::AlertText areaAlert{0, 9, 22};

inline void initialize(State& s, Port* port) {
    ScreenCall call(s, 0x10713d10, port);
    auto& c = call.cpu;
    call.save<21>();
    const Word at = c.r(3), base = c.r(4), cells = c.r(5), id = c.r(6);
    c.set({{21, at}, {22, base}, {23, cells}, {24, id}});
    call.push(0x70);
    const Word box = call.local(0x98);
    for (unsigned i = 0; i < 4; ++i) c.put32(box + 4*i, c.r(7+i));
    const Word parent = Word(c.i16(box + 42)), flags = c.u32(box + 32), ink = c.u16(box + 38);
    Word columns = c.u8(box + 19), widths = c.u32(box + 20), rows = c.u8(box + 27), heights = c.u32(box + 28);
    c.set({{29, flags}, {30, ink}, {31, parent}});
    c.compare(0, Signed(parent), -1);
    if (parent != ~Word{}) {
        // A pop-up starts at its origin with one column. Its anchor
        // supplies the actual rectangle during the first layout.
        columns = 1;
        widths = heights = rows = 0;
        for (Word offset : {8, 0, 12, 4}) c.put32(box + offset, 0);
    }
    c.set({{25, columns}, {26, widths}, {27, rows}, {28, heights}});
    const auto fill = [&](Word dest, Word value, Word count, Word back) {
        call.args({dest, value, count});
        call.memory<0x10778300>(back);
    };
    if (parent != ~Word{}) {
        fill(at + 0xbb2, 1, 30, 0x10713d98);
        fill(at + 0xbd0, 1, 30, 0x10713da8);
    }
    const auto order = [&](Word first, Word back) {
        const auto a = c.i32(first), b = c.i32(first + 8);
        c.set(3, Word(a));
        c.compare(0, a, b);
        if (a > b) {
            call.args({first, first + 8, 4});
            call.owned<try_modern_utils>(0x10745e00, back);
        }
    };
    order(box, 0x10713dc8);
    order(box + 4, 0x10713de8);
    const Word left = std::max(0, c.i32(box));
    c.put32(box, left);
    c.put32(box + 4, std::max(0, c.i32(box + 4)));
    const auto canvas = gui_canvas(s);
    c.put32(box + 8, std::min(canvas.width - 1, c.i32(box + 8)));
    const Signed bottom = c.i32(box + 12);
    c.compare(0, bottom, canvas.height - 1);
    c.put32(box + 12, std::min(canvas.height - 1, bottom));
    c.put32(at, left);
    for (Word offset : {4, 8, 12}) c.put32(at + offset, c.u32(box + offset));
    c.put8(at + 0xbb0, columns);
    c.put8(at + 0xbb1, rows);
    c.put32(at + 0x10, 0x7fffffff);
    c.put32(at + 0x14, 0);
    c.set({{6, 0x7fffffff}, {7, c.u32(at + 12)}});
    fill(at + 0xb7c, 0, 52, 0x10713e90);
    c.put8(at + 0xbef, 0);
    c.put16(at + 0x20c, ink);
    c.put32(at + 0x200, 0);
    c.put32(at + 0xba8, 0);
    c.put16(at + 0x210, 0xffff);
    c.put16(at + 0x20e, parent);
    c.put8(at + 0xbee, 1);
    c.put16(at + 0xb76, 0xffff);
    c.put32(at + 0x204, base);
    c.put32(at + 0x208, cells);
    c.put16(at + 0xb72, id);
    c.put32(at + 0x18, flags);
    c.put32(at + 0x1fc, ~Word{});
    c.set({{3, ~Word{}}, {4, 0}});
    call.record(c.u32(at + 0x18) & 0x80000);
    if (!(flags & 0x80000)) {
        const auto weights = [&](Word dest, Word src, Word count, Word back) {
            if (src && count > 0 && count < 30) {
                call.args({dest, src, count});
                call.memory<0x10739ef0>(back);
            } else fill(dest, 1, count, back + 20);
        };
        weights(at + 0xbb2, widths, c.u8(at + 0xbb0), 0x10713f04);
        weights(at + 0xbd0, heights, c.u8(at + 0xbb1), 0x10713f40);
    }
    call.finish<21>(0x70, c.r(3));
}

inline void layoutScroll(State& s, Port* port) {
    ScreenCall call(s, 0x10714a90, port);
    auto& c = call.cpu;
    const Area area{c.r(3)};
    const Word at = area.at, xInset = c.r(4), yInset = c.r(5), bar = area.bar();
    const Word right = c.u32(at + 8) - xInset;
    c.put32(bar, right - 19);
    c.put32(bar + 4, c.u32(at + 4) + yInset);
    c.put32(bar + 8, c.u32(at + 8) - xInset);
    c.put32(bar + 12, c.u32(at + 12) - yInset);
    c.put32(bar + 16, c.u32(bar + 4) + 20);
    c.put32(bar + 20, c.u32(bar + 12) - 20);
    Word row = c.u32(at + 0x1fc);
    if (row != ~Word{}) {
        if (Signed(row) < 0) c.put32(at + 0x1fc, row = 0);
        if (Signed(row) > c.i32(at + 0x14)) c.put32(at + 0x1fc, row = c.u32(at + 0x14));
        Word first = 0;
        while (Signed(half(first)) < Signed(area.count(c)) && c.i32(area.control(c, first) + 0x24) < Signed(row))
            ++first;
        c.put16(at + 0xb76, first);
    } else row = 0;
    c.put32(bar + 28, row);
    const Word visible = c.u8(at + 0xbb1), limit = c.u32(at + 0x14) - visible + 1;
    c.put32(bar + 24, limit);
    const Word top = c.u32(bar + 16), span = c.u32(bar + 20) - top + 1;
    Word size = divide_signed<4>(visible * span, visible + limit);
    c.put32(bar + 32, size);
    c.compare(0, Signed(size), 10);
    size = std::max(Signed(size), 10);
    c.put32(bar + 32, size);
    const Word active = c.toc(-0x5c2c), travel = row * (span - size);
    const Word start = top + divide_signed<4>(travel, limit);
    c.put32(bar + 36, start);
    c.put32(bar + 40, start + size - 1);
    c.put32(bar + 44, 0);
    c.put8(bar + 48, 0);
    c.put8(at + 0xbef, 1);
    c.put32(active, bar);
    c.set({{4, active}, {5, 1}, {6, 0}, {7, start + size - 1}, {8, start}, {9, size}, {10, row}});
    c.finish();
}

inline void move(State& s, Port* port) {
    ScreenCall call(s, 0x10714ef0, port);
    auto& c = call.cpu;
    call.save<26>();
    const Word at = c.r(3), running = c.toc(-0x7bac), message = c.toc(-0x7ba8), source = c.toc(-0x3fec);
    c.set({{26, at}, {29, running}, {30, message}, {31, source}});
    call.push(0xf0);
    Word dx = c.r(4) - c.u32(at), dy = c.r(5) - c.u32(at + 4);
    c.set({{3, c.u32(at + 4)}, {27, dy}, {28, dx}});
    const auto constrain = [&](Word axis, Word& delta, Word high, compat::AlertSite lowSite, compat::AlertSite highSite) {
        const auto warn = [&](compat::AlertSite site) {
            compat::source_alert(call, source, message, site, areaAlert);
            c.put8(running, 0);
        };
        const Word start = c.u32(at + axis) + delta;
        call.record(start);
        if (Signed(start) < 0) {
            warn(lowSite);
            delta = -c.u32(at + axis);
            c.set(axis ? 27 : 28, delta);
        }
        const Word end = c.u32(at + axis + 8) + delta;
        c.compare(0, Signed(end), Signed(high));
        if (Signed(end) > Signed(high)) {
            warn(highSite);
            const Word old = c.u32(at + axis + 8);
            delta = high - old;
            c.s.wr<1>(guest::reg::xer_ca, high >= old);
            c.set(axis ? 27 : 28, delta);
        }
    };
    const auto canvas = gui_canvas(s);
    constrain(0, dx, canvas.width - 1, {0x337, 0xb8, 0x50, 0x10714f40}, {0x33c, 0x98, 0x48, 0x10714fa8});
    constrain(4, dy, canvas.height - 1, {0x341, 0x78, 0x40, 0x1071500c}, {0x346, 0x58, 0x38, 0x10715074});
    c.compare(0, Signed(dx ? dx : dy), 0);
    if (dx || dy) {
        for (Word off : {0, 4, 8, 12})
            c.put32(at + off, c.u32(at + off) + ((off & 4) ? dy : dx));
    }
    call.finish<26>(0xf0, c.r(3));
}

// A menu opens beside its anchor unless it is a drop-down. A submenu
// inherits the direction in which its parent opened.
inline void position(State& s, Port* port) {
    ScreenCall call(s, 0x10714c30, port);
    auto& c = call.cpu;
    call.begin<30>(0x70);
    const Word at = c.r(3), x = c.r(4), y = c.r(5);
    const Word source = c.toc(-0x3fec), message = c.toc(-0x7ba8);
    c.set({{31, source}, {30, message}});
    const auto anchorId = [&] { return Word(c.i16(at + 0x20e)); };
    const Word index = anchorId();
    c.compare(0, Signed(index), -1);
    if (index == ~Word{}) {
        compat::source_alert(call, source, message, {0x2ce, 0x40, 0x38, 0x10714c70}, areaAlert);
        c.set(3, c.toc(-0x7bac));
        c.put8(c.r(3), 0);
        return call.restore<30>(0x70);
    }
    const Word anchor = c.u32(at + 0x208) + index * controlStride;
    const Word parentId = Word(c.i16(anchor + 0x72));
    const Word parent = parentId == ~Word{} ? 0 : c.u32(at + 0x204) + parentId * areaStride;
    const auto canvas = gui_canvas(s);
    const auto midpoint = canvas.width / 2;
    constexpr Word dropdown = 0x100;
    const bool submenu = parentId != ~Word{} && c.i16(parent + 0x20e) != -1 && !(c.u32(parent + 0x18) & dropdown);
    const Word height = c.u32(at + 12) - c.u32(at + 4), flags = c.u32(at + 0x18);
    const auto width = [&] { return c.u32(at + 8) - c.u32(at); };
    c.set(7, anchor);
    if (!submenu && (flags & dropdown)) {
        const Word bottom = c.u32(anchor + 0x1c);
        const Word offset = bottom + height;
        c.set({{8, bottom}, {9, height}});
        if (Signed(offset + 3) < canvas.height) c.put32(y, bottom + 3);
        else {
            const Word above = c.u32(anchor + 0x14) - 3;
            c.put32(y, above - height);
        }
        const Word base = c.u32(at + 0x208), current = base + anchorId() * controlStride;
        const Word left = c.u32(current + 0x10);
        c.set({{5, base}, {6, current}});
        c.compare(0, Signed(left), midpoint);
        if (Signed(left) <= midpoint) c.put32(x, left);
        else {
            const Word w = width();
            c.set({{5, c.u32(at)}, {3, w}});
            c.put32(x, c.u32(current + 0x18) - w);
        }
    } else {
        const Word top = c.u32(anchor + 0x14);
        const bool above = (Signed(height + top) >= canvas.height && (submenu || !(flags & 0x800000))) ||
                           (!submenu && (flags & 0x400000));
        if (above) {
            const Word vertical = c.u32(anchor + 0x1c) - height;
            call.carry(-vertical & ~vertical, 31);
            c.put32(y, std::max(0, Signed(vertical)));
        } else c.put32(y, top);
        // Either output can alias caller state. Read the anchor again.
        const Word base = c.u32(at + 0x208), current = base + anchorId() * controlStride;
        bool left;
        if (submenu) {
            const Word areas = c.u32(at + 0x204);
            const Word owner = areas + Word(c.i16(current + 0x72)) * areaStride;
            const Word edge = c.u32(base + Word(c.i16(owner + 0x20e)) * controlStride + 0x18);
            c.set({{5, edge}, {6, base}, {7, areas}, {8, current}});
            c.compare(0, Signed(edge), c.i32(owner));
            left = Signed(edge) >= c.i32(owner);
        } else {
            const Word start = c.u32(current + 0x10);
            c.set({{5, current}, {6, start}, {8, flags}, {9, top}});
            const Word sideFlags = c.u32(at + 0x18);
            const Word test = Signed(start) > midpoint && !(sideFlags & 0x200000) ? 0 : sideFlags & 0x100000;
            call.record(test);
            left = (Signed(start) > midpoint && !(sideFlags & 0x200000)) || test;
        }
        if (left) {
            const Word w = width(), start = c.u32(current + 0x10);
            if (submenu) c.set({{5, start}, {6, c.u32(at)}});
            else c.set(5, c.u32(at));
            c.set(3, w);
            c.put32(x, start - 3 - w);
        } else {
            c.set(3, c.u32(current + 0x18));
            c.put32(x, c.r(3) + 3);
        }
    }
    call.restore<30>(0x70);
}
} // namespace cm::aot::area

#pragma once
#include "geometry.hpp"

namespace cm::aot::area {
inline void open(State& s, Port* port) {
    ScreenCall call(s, 0x10713f70, port);
    auto& c = call.cpu;
    call.begin<31>(0x50);
    const Word at = c.r(3), x = call.local(0x3c), y = call.local(0x38);
    c.set({{31, at}, {4, x}, {5, y}});
    call.owned<try_modern_area>(0x10714c30, 0x10713f90);
    c.set(4, c.u32(x));
    c.compare(0, c.i32(at), c.i32(x));
    bool moved = c.u32(at) != c.u32(x);
    if (!moved) {
        c.set(3, c.u32(at + 4));
        c.compare(0, c.i32(at + 4), c.i32(y));
        moved = c.u32(at + 4) != c.u32(y);
    }
    if (moved) {
        call.args({at, c.u32(x), c.u32(y)});
        call.owned<try_modern_area>(0x10714ef0, 0x10713fbc);
    }
    c.put8(at + 0xbee, 1);
    call.args({at, 0});
    call.owned<try_modern_area>(0x10714110, 0x10713fd0);
    call.flush(at, 0x10713fe4);
    call.restore<31>(0x50);
}

inline void close(State& s, Port* port) {
    ScreenCall call(s, 0x10714000, port);
    auto& c = call.cpu;
    call.begin<28>(0x50);
    const Area area{c.r(3)};
    const Word at = area.at;
    c.set(31, at);
    const Word visible = byte(c.u8(at + 0xbee));
    call.record(visible);
    if (visible) {
        Word first = area.first(c);
        c.compare(0, Signed(first), -1);
        if (first != ~Word{}) {
            c.set({{28, first}, {29, first*2}, {30, 0}});
            while (true) {
                c.set(3, half(first));
                c.compare(0, Signed(half(first)), Signed(area.count(c)));
                if (Signed(half(first)) >= Signed(area.count(c))) break;
                c.put8(area.control(c, first) + 0x17a, 0);
                const Word child = Word(c.i16(area.control(c, first) + 0x74));
                c.set({{4, c.u32(at + 0x208)}, {5, first*2 + 0x212}});
                c.compare(0, Signed(child), -1);
                if (child != ~Word{}) {
                    c.set(3, c.u32(at + 0x204) + child * areaStride);
                    call.owned<try_modern_area>(0x10714000, 0x1071408c);
                }
                ++first;
                c.set({{28, first}, {29, first*2}});
            }
        }
        c.put8(at + 0xbee, 0);
        const Word image = c.u32(at + 0x200);
        c.set(5, image);
        c.compare_logical(0, image, 0);
        if (image) {
            call.graphics(0x1076b140, 0x107140c4, {c.u32(at), c.u32(at+4), image});
            call.graphics(0x1076b7e0, 0x107140cc, {c.u32(at + 0x200)});
            c.put32(at + 0x200, 0);
            call.flush(at, 0x107140e8);
        }
    }
    call.restore<28>(0x50);
}

// Weighted columns and rows share inclusive bounds. The last cell
// absorbs the rounding remainder and the intervening lines take one pixel.
struct Axis {
    Word count, weights, starts, ends;
    void arrange(Cpu& c, Word inset, Word span) const {
        Word total = 0;
        const Word n = c.u8(count);
        for (Word i = 0; i < n; ++i) total += c.u8(weights + i);
        Word cumulative = 0, i = 0;
        for (; i < c.u8(count); ++i) {
            cumulative += c.u8(weights + i);
            const Word start = i ? c.u32(ends + 4 * (i-1)) + 2 : inset;
            c.put32(starts + 4*i, start);
            const Word extent = i + 1 < Word(c.u8(count)) ? Word(divide_signed<4>(cumulative * span, total)) : span;
            c.set(4, inset + extent - 1);
            c.put32(ends + 4*i, c.r(4));
        }
        c.set({{3, Word(c.u8(count)) - 1}, {5, i*4}, {6, cumulative}, {7, i}});
        c.compare(0, Signed(i), Signed(c.r(3)));
    }
};

inline void erase(State& s, Port* port) {
    ScreenCall call(s, 0x10714630, port);
    auto& c = call.cpu;
    call.save<27>();
    const Word at = c.r(3), source = c.toc(-0x3fec), message = c.toc(-0x7ba8), running = c.toc(-0x7bac);
    c.set({{27, at}, {28, source}, {29, message}, {30, running}});
    call.push(0xa0);
    const auto done = [&]{ call.finish<27>(0xa0, c.r(3)); };
    if (c.i16(at + 0x20e) != -1) {
        c.put8(at + 0xbee, 0);
        const Word parent = Word(c.i16(at + 0x20e)), base = c.u32(at + 0x208), id = Word(c.i16(at + 0xb72));
        c.set({{4, base}, {5, id}});
        c.put16(base + parent * controlStride + 0x74, id);
    }
    c.put16(at + 0xb76, 0);
    const Word flags = c.u32(at + 0x18);
    c.set(3, flags);
    call.record(flags & 0x80000);
    if (flags & 0x80000) return done();
    const auto valid = [&](Word count, compat::AlertSite site) {
        c.compare_logical(0, count, 0);
        if (!count) return false;
        c.compare_logical(0, count, 30);
        if (count <= 30) return true;
        compat::source_alert(call, source, message, site, areaAlert);
        c.put8(running, 0);
        return false;
    };
    if (!valid(c.u8(at + 0xbb0), {0x1f1, 0x68, 0x40, 0x107146bc})) return done();
    const Word rows = c.u8(at + 0xbb1);
    c.set(8, rows);
    if (!valid(rows, {0x1fb, 0x48, 0x38, 0x10714724})) return done();
    const Word x = flags & 1 ? 0 : 2, y = flags & 1 ? 0 : (flags & 16 || rows == 1) ? 2 : 8;
    Word width = c.u32(at + 8) - c.u32(at) + 1 - 2*x;
    const Word height = c.u32(at + 12) - c.u32(at + 4) + 1 - 2*y;
    c.set({{28, height}, {29, width}, {30, y}, {31, x}, {6, c.u32(at)}, {7, 2*x}});
    const auto needed = Signed(c.u32(at + 0x14) + 1);
    c.compare(0, needed, Signed(rows));
    if (needed > Signed(rows)) {
        call.args({at, x, y});
        call.owned<try_modern_area>(0x10714a90, 0x107147e4);
        width -= 22;
        c.set(29, width);
    }
    Axis{at + 0xbb0, at + 0xbb2, at + 0x1c, at + 0x10c}.arrange(c, x, width);
    Axis{at + 0xbb1, at + 0xbd0, at + 0x94, at + 0x184}.arrange(c, y, height);
    done();
}

// A zero origin requests grid placement on that axis. Both a full
// repaint and a scroll write the same absolute rectangle to the control.
struct Bounds {
    Word left, top, right, bottom;
};
inline Bounds placeControl(Cpu& c, Word at, Word item, Word relativeRow) {
    const Word left = c.u32(item+0x28), top = c.u32(item+0x30);
    Word x = left, y = top, right = c.u32(item+0x2c), bottom = c.u32(item+0x34);
    if (!left) {
        const Word col = at + 4 * c.u32(item + 0x20);
        x = c.u32(at) + c.u32(col + 0x1c);
        right = c.u32(at) + c.u32(col + 0x10c);
        c.set(5, c.u32(at));
    }
    if (!top) {
        const Word line = at + 4 * (relativeRow + c.u32(at + 0x10));
        y = c.u32(at+4) + c.u32(line + 0x94);
        bottom = c.u32(at+4) + c.u32(line + 0x184);
        c.set(5, c.u32(at+4));
    }
    c.put32(item+0x10, x);
    c.put32(item+0x18, right);
    c.put32(item+0x14, y);
    c.put32(item+0x1c, bottom);
    return {x, y, right, bottom};
}

inline void draw(State& s, Port* port) {
    ScreenCall call(s, 0x10714110, port);
    auto& c = call.cpu;
    call.save<26>();
    const Area area{c.r(3)};
    const Word at = area.at, refresh = c.r(4), source = c.toc(-0x3fec), message = c.toc(-0x7ba8), ink = c.toc(-0x7bc4);
    c.set({{26, message}, {27, at}, {28, refresh}, {29, 0}, {30, source}, {31, ink}});
    call.push(0x80);
    c.compare(0, Signed(area.first(c)), -1);
    if (area.first(c) == ~Word{}) {
        compat::source_alert(call, source, message, {0xf5, 0x40, 0x38, 0x1071415c}, areaAlert);
        c.set({{4, c.toc(-0x7bac)}, {3, at}});
        c.put8(c.r(4), 0);
        call.owned<try_modern_area>(0x10714630, 0x107141a0);
    }
    if (byte(refresh) && c.u32(at + 0x200)) {
        call.graphics(0x1076b7e0, 0x107141b8, {c.u32(at + 0x200)});
        c.put32(at + 0x200, 0);
    }
    const auto capture = [&](Word inset, Word back) {
        call.graphics(0x1076b020, back, {c.u32(at), c.u32(at+4), c.u32(at+8)-inset, c.u32(at+12), 0});
        c.put32(at + 0x200, c.r(3));
    };
    if (c.i16(at + 0x20e) != -1 && !c.u32(at + 0x200)) capture(0, 0x107141f0);
    call.graphics(0x1076d6e0, 0x10714214, {c.u32(at), c.u32(at+4), c.u32(at+8), c.u32(at+12),
                                         c.u32(at+0x18), c.u16(at+0x20c), 0});
    if (c.u32(at + 0x18) & 0x80000) {
        const auto lines = [&](bool horizontal) {
            const Word axis = horizontal ? 4 : 0;
            for (Word i = 1;; ++i) {
                const Word n = c.u8(at + (horizontal ? 0xbb1 : 0xbb0));
                c.set({{26, i}, {9, n}, {horizontal ? 6u : 5u, i}});
                c.compare(0, Signed(i), Signed(n));
                if (i >= n) break;
                const Word first = c.u32(at + axis), span = c.u32(at + axis + 8) - first + 1;
                const Word pos = first + divide_signed<4>(i * span, n);
                call.graphics(0x1076a140, horizontal ? 0x1071425c : 0x107142ac,
                    {horizontal ? c.u32(at) : pos, horizontal ? pos : c.u32(at+4),
                     horizontal ? c.u32(at+8) : pos, horizontal ? pos : c.u32(at+12), 2, c.u16(ink), n, first});
            }
        };
        lines(true);
        lines(false);
        return call.finish<26>(0x80, c.r(3));
    }
    if (c.u8(at + 0xbef) && !c.u32(at + 0x200)) capture(22, 0x107142f8);
    bool stop = false;
    for (Word i = area.first(c);; ++i) {
        c.set({{30, i}, {31, i*2}, {3, half(i)}});
        if (Signed(half(i)) >= Signed(area.count(c)) || stop) break;
        const Word item = area.control(c, i), row = c.u32(item + 0x24);
        const Word first = c.u32(area.control(c, area.first(c)) + 0x24);
        const Word last = Word(c.u8(at + 0xbb1)) - 1;
        c.set({{3, last}, {4, row - first}, {5, area.index(c, area.first(c)) * controlStride},
               {6, first}, {7, item}, {8, row}});
        if (Signed(row - first) > Signed(last)) {
            stop = true;
            c.set(29, 1);
            continue;
        }
        const auto box = placeControl(c, at, item, row-first);
        c.set({{9, box.left}, {10, box.top}, {4, refresh}, {3, area.control(c, i)}});
        call.owned<try_modern_guio>(0x10725ec0, 0x107143e4);
    }
    const Word scroll = byte(c.u8(at + 0xbef));
    call.record(scroll);
    if (scroll) {
        c.set(3, at);
        call.owned<try_modern_area>(0x10715110, 0x10714420);
    }
    call.finish<26>(0x80, c.r(3));
}

inline void drawScroll(State& s, Port* port) {
    ScreenCall call(s, 0x10715110, port);
    auto& c = call.cpu;
    call.save<25>();
    const Word at = c.r(3), glyph = c.toc(-0x5c30), ink = c.toc(-0x7bd4), fill = c.toc(-0x7bc4);
    const Word source = c.toc(-0x3fec), message = c.toc(-0x7ba8);
    c.set({{25, at}, {26, source}, {27, message}, {29, ink}, {30, glyph}, {31, fill}});
    call.push(0x80);
    const Word enabled = byte(c.u8(at + 0xbef));
    call.record(enabled);
    if (!enabled) {
        compat::source_alert(call, source, message, {0x366, 0x40, 0x38, 0x1071515c}, areaAlert);
        c.set(3, c.toc(-0x7bac));
        c.put8(c.r(3), 0);
        return call.finish<25>(0x80, c.r(3));
    }
    const Word bar = Area{at}.bar();
    const auto field = [&](Word offset) { return c.u32(bar + offset); };
    if (!field(0x2c)) {
        call.graphics(0x1076b020, 0x107151c0, {field(0), field(4), field(8), field(12), 0});
        c.put32(bar + 0x2c, c.r(3));
    }
    const auto box = [&](Word top, Word bottom, Word flags, Word color, Word back) {
        call.graphics(0x1076d6e0, back, {field(0), top, field(8), bottom, flags, c.u16(color), 0});
    };
    const auto button = [&](bool down) {
        const Word which = down ? 2 : 1, pressed = c.u8(bar + 0x30);
        c.compare_logical(0, pressed, which);
        const Word inset = pressed == which ? 2 : 0;
        c.set({{26, inset}, {27, inset}});
        box(down ? field(20)+1 : field(4), down ? field(12) : field(16)-1, inset ? 0x70 : 0x30, fill,
            down ? 0x107152dc : 0x10715208);
        const Word x = Word((20 - c.u8(glyph)) / 2), y = Word((20 - c.u8(glyph+1)) / 2);
        if (down) c.set({{7, 20u - c.u8(glyph+1)}, {8, field(0)}, {9, x}});
        else c.set({{28, glyph+1}, {7, 20u - c.u8(glyph)}, {8, field(4)}});
        call.graphics(0x1076a790, down ? 0x1071532c : 0x10715258,
                      {field(0)+inset+x, (down ? field(20)+1 : field(4))+inset+y,
                       c.u16(ink), down ? c.toc(-0x5c34) : glyph});
    };
    button(false);
    box(field(16), field(20), 2, ink, 0x10715278);
    box(field(36), field(40), 0x30, fill, 0x10715298);
    button(true);
    call.finish<25>(0x80, c.r(3));
}

// Move by row distance, not the number of controls. On a backward move
// the first visible slot is the first control of the destination row.
inline Word scrollIndex(Cpu& c, Area area, Signed delta) {
    const Word first = area.first(c);
    const auto row = [&](Word i) { return c.u32(area.control(c, i) + 0x24); };
    const Word start = row(first);
    Word i = first;
    if (delta > 0) {
        while (Signed(row(i) - start) < delta) {
            if (Signed(half(++i)) >= Signed(area.count(c))) return i-1;
        }
    } else {
        while (Signed(row(i) - start) > delta) {
            if (Signed(half(--i)) < 0) {
                ++i;
                break;
            }
        }
        i = half(i);
        while (half(i) && row(i-1) == row(i)) --i;
        c.set({{7, i*2}, {8, i*2}});
    }
    return i;
}

inline void scroll(State& s, Port* port) {
    ScreenCall call(s, 0x10715340, port);
    auto& c = call.cpu;
    call.begin<29>(0x50);
    const Area area{c.r(3)};
    const Word at = area.at, delta = c.r(4);
    c.set({{29, at}, {30, delta}});
    const Word visible = c.u8(at + 0xbb1);
    c.compare_logical(0, visible, 0);
    if (!visible) return call.restore<29>(0x50);
    c.compare(0, Signed(area.count(c)), 0);
    if (Signed(area.count(c)) <= 0) return call.restore<29>(0x50);
    const Word image = c.u32(at + 0x200);
    c.set(5, image);
    if (image) call.graphics(0x1076b140, 0x10715390, {c.u32(at), c.u32(at+4), image});
    c.put16(at + 0xb76, scrollIndex(c, area, Signed(delta)));
    for (Word i = area.first(c);; ++i) {
        c.set({{30, i}, {31, i*2}});
        const Word index = half(i);
        c.compare(0, Signed(index), -1);
        if (index == ~Word{}) break;
        c.compare(0, Signed(index), Signed(area.count(c)));
        if (Signed(index) >= Signed(area.count(c))) break;
        const Word item = area.control(c, i), base = area.index(c, area.first(c)) * controlStride;
        const Word start = c.u32(c.u32(at + 0x208) + base + 0x24), row = c.u32(item + 0x24);
        const Word last = Word(c.u8(at + 0xbb1)) - 1;
        c.set({{5, base}, {7, start}, {8, row}});
        c.compare(0, Signed(row - start), Signed(last));
        if (Signed(row - start) > Signed(last)) break;
        const auto box = placeControl(c, at, item, row-start);
        c.set({{3, area.control(c, i)}, {4, 0}, {6, item}, {7, box.top}, {9, box.left}, {10, box.right}});
        call.owned<try_modern_guio>(0x10725ec0, 0x10715580);
    }
    call.graphics(0x107692f0, 0x10715600, {c.u32(at), c.u32(at+4), c.u32(at+8)-22, c.u32(at+12)});
    call.args({c.toc(-0x7bb0), Word(c.i16(at+0xb72)), c.u32(area.control(c, area.first(c))+0x24), c.u32(at+0x208)});
    call.owned<try_modern_screen_manager>(0x107403c0, 0x1071562c);
    call.restore<29>(0x50);
}
} // namespace cm::aot::area

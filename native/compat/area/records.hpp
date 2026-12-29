#pragma once
#include "compat/display/screen_call.hpp"

namespace cm::aot::area {
using namespace screen_objects;

inline void convertColor(State& s, Port* port) {
    ScreenCall call(s, 0x10715650, port);
    auto& c = call.cpu;
    const Word at = c.r(3);
    call.save<32>();
    call.spill(31);
    c.set(31, at);
    call.push(0x40, 4);
    if (byte(c.r(4))) {
        call.color(layout::Color::unpack(c.u16(at + 0x20c)), 0x10715684);
        c.put16(at + 0x20c, c.r(3));
    }
    call.restore<31>(0x40);
}

inline void dispose(State& s, Port* port) {
    ScreenCall call(s, 0x10714440, port);
    auto& c = call.cpu;
    call.begin<30>(0x40);
    const Area area{c.r(3)};
    const Word current = c.toc(-0x5c2c);
    c.set({{30, area.at}, {31, current}});
    const auto release = [&](Word at, Word back) {
        const Word image = c.u32(at);
        c.set(3, image);
        c.compare_logical(0, image, 0);
        if (image) {
            call.graphics(0x1076b7e0, back);
            c.put32(at, 0);
        }
    };
    release(area.at + 0xba8, 0x1071446c);
    release(area.at + 0x200, 0x10714484);
    c.set(3, area.bar());
    const Word active = c.u32(current);
    c.compare_logical(0, area.bar(), active);
    if (area.bar() == active) c.put32(current, 0);
    call.restore<30>(0x40);
}

inline void setRow(State& s, Port* port) {
    ScreenCall call(s, 0x107145f0, port);
    auto& c = call.cpu;
    const Word at = c.r(3), visible = c.u8(at + 0xbb1), last = c.u32(at + 0x14);
    const Word limit = last - visible + 1;
    c.compare(0, Signed(c.r(4)), Signed(limit));
    c.set(5, Signed(c.r(4)) < Signed(limit) ? c.r(4) : limit);
    const Word row = layout::firstRow(c.r(4), last, visible);
    call.carry(-c.r(5) & ~c.r(5), 31);
    c.put32(at + 0x1fc, row);
    c.finish();
}

inline void firstRow(State& s, Port* port) {
    ScreenCall call(s, 0x107145b0, port);
    auto& c = call.cpu;
    const Area area{c.r(3)};
    const Word enabled = byte(c.u8(area.at + 0xbef));
    call.record(enabled);
    Word row = 0;
    if (enabled) {
        c.set(4, c.u32(area.at + 0x208));
        row = c.u32(area.control(c, area.first(c)) + 0x24);
    }
    c.set(3, row);
    c.finish();
}

// Insert after existing controls on the same row, moving only their indices.
inline void insert(State& s, Port* port) {
    ScreenCall call(s, 0x107144c0, port);
    auto& c = call.cpu;
    const Area area{c.r(3)};
    const Word id = half(c.r(4));
    c.set(6, id);
    c.compare(0, Signed(id), -1);
    if (id == ~Word{}) return c.finish();
    const Word count = area.count(c);
    c.set(5, count);
    c.compare(0, Signed(count), display::table::guio_capacity);
    if (Signed(count) >= Signed(display::table::guio_capacity)) return c.finish();
    const Word frozen = c.u32(area.at + 0x18) & 0x80000;
    call.record(frozen);
    if (frozen) return c.finish();
    c.put16(area.at + 0xb74, count + 1);
    const Word offset = id * controlStride;
    const auto row = [&] { return c.u32(c.u32(area.at + 0x208) + offset + 0x24); };
    if (Signed(row()) < c.i32(area.at + 0x10)) c.put32(area.at + 0x10, row());
    if (Signed(row()) > c.i32(area.at + 0x14)) c.put32(area.at + 0x14, row());
    Word pos = half(area.count(c) - 2);
    c.set({{8, offset}, {5, area.count(c)}, {6, 2 * pos}, {7, 2 * pos}});
    for (;; --pos) {
        // DISPLAY returns this cursor unchanged to the GUI_UTILS grid builder.
        c.set(11, pos);
        call.record(half(pos));
        if (Signed(half(pos)) < 0) break;
        const Word base = c.u32(area.at + 0x208), other = area.index(c, pos);
        const Word priorRow = c.u32(base + other * controlStride + 0x24);
        const Word newRow = c.u32(base + offset + 0x24);
        c.set({{5, priorRow}, {9, base}, {10, other}});
        c.compare(0, Signed(newRow), Signed(priorRow));
        if (Signed(newRow) >= Signed(priorRow)) {
            c.set(3, area.at + 2 * half(pos));
            c.put16(area.slot(half(pos) + 1), id);
            return c.finish();
        }
        c.put16(area.slot(pos + 1), other);
        c.set({{6, 2 * (pos - 1)}, {7, 2 * (pos - 1)}});
    }
    c.put16(area.slot(0), id);
    c.finish();
}
} // namespace cm::aot::area

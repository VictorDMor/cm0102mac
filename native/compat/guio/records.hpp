#pragma once
#include "compat/display/screen_call.hpp"
#include "adaptive_gui.hpp"

namespace cm::aot::guio {
using namespace screen_objects;

inline void convertColors(State& s, Port* port) {
    ScreenCall call(s, 0x10726ae0, port);
    auto& c = call.cpu;
    const Word at = c.r(3);
    call.save<26>();
    c.set(31, at);
    call.push(0x50, 4);
    if (byte(c.r(4))) {
        const Word mask = half(c.r(5));
        c.set({{5, mask}, {6, mask & 1}, {30, mask & 2}, {29, mask & 4}});
        // The last enabled source supplies the colour for every selected field.
        layout::Color rgb{};
        constexpr Word fields[]{0x6a, 0x6c, 0x70};
        for (unsigned i = 0; i < 3; ++i)
            if (mask & (1u << i)) rgb = layout::Color::unpack(c.u16(at + fields[i]));
        if (mask & 7) c.set({{26, rgb.blue}, {27, rgb.green}, {28, rgb.red}});
        for (unsigned i = 0; i < 3; ++i) {
            const Word bit = mask & (1u << i);
            c.compare(0, Signed(bit), 0);
            if (bit) {
                call.color(rgb, 0x10726b88 + 32 * i);
                c.put16(at + fields[i], c.r(3));
            }
        }
    }
    call.finish<26>(0x50, c.r(3));
}

// A cached image is shared by name. Private images are disposed directly.
inline void releaseImage(ScreenCall& call, Word at, Word compareBack, Word disposeBack) {
    auto& c = call.cpu;
    const Word image = c.u32(at + 0x5c);
    c.compare_logical(0, image, 0);
    if (!image) return;
    call.args({c.toc(-0x5bd0), at + 0x78});
    call.string<0x1077dc90>(compareBack);
    c.compare(0, Signed(c.r(3)), 0);
    if (c.r(3)) {
        call.graphics(0x1076b7e0, disposeBack, {c.u32(at + 0x5c)});
    } else {
        const Word refs = c.toc(-0x5bf0), count = Word(c.i16(refs)) - 1;
        c.set({{4, refs}, {3, count}});
        c.put16(refs, count);
    }
    c.put32(at + 0x5c, 0);
}

inline void dispose(State& s, Port* port) {
    ScreenCall call(s, 0x10726a50, port);
    auto& c = call.cpu;
    call.begin<31>(0x40);
    const Word at = c.r(3);
    c.set(31, at);
    const Word background = c.u32(at + 0x4c);
    c.set(3, background);
    c.compare_logical(0, background, 0);
    if (background) {
        call.graphics(0x1076b7e0, 0x10726a74);
        c.put32(at + 0x4c, 0);
    }
    releaseImage(call, at, 0x10726a94, 0x10726aa4);
    call.restore<31>(0x40);
}

inline void describe(State& s, Port* port) {
    ScreenCall call(s, 0x10725dc0, port);
    auto& c = call.cpu;
    const Word at = c.r(3);
    // Snapshot the output pointers before any store. They may alias the
    // parameter area. The first seven are passed in registers.
    call.save<21>();
    Word out[19];
    for (unsigned i = 0; i < 7; ++i) out[i] = c.r(i + 4);
    for (unsigned i = 0; i < 12; ++i) out[i + 7] = c.u32(call.local(0x38 + i * 4));
    for (unsigned i = 0; i < 7; ++i) c.put32(out[i], c.u32(at + 0xc + 4*i));
    c.put32(out[7], c.u32(at + 0x38));
    c.put16(out[8], c.u16(at + 0x6a));
    c.put16(out[9], c.u16(at + 0x6c));
    c.put32(out[10], c.u32(at + 0x3c));
    c.put16(out[11], c.u16(at + 0x6e));
    c.set(4, c.u16(at + 0x70));
    c.put16(out[12], c.r(4));
    c.put32(out[13], at + 0x78);
    c.put32(out[14], c.u32(at + 0x40));
    c.put32(out[15], c.u32(at + 8));
    c.put32(out[16], c.u32(at + 0x48));
    c.put16(out[17], c.u16(at + 0x72));
    c.put32(out[18], c.u32(at + 0x54));
    const auto parent = c.i16(out[17]);
    c.compare(0, parent, -1);
    if (parent != -1) {
        const Word offset = Word(parent) * areaStride, base = c.u32(at);
        c.set({{4, offset}, {5, base}});
        const auto linked = c.i16(base + offset + 0x20e);
        c.compare(0, linked, -1);
        if (linked != -1) c.put32(out[13], at + 0x7d);
    }
    for (unsigned reg = 21; reg < 32; ++reg) c.set(reg, c.u32(c.sp() - (32-reg)*4));
    c.finish();
}

inline void initialize(State& s, Port* port) {
    ScreenCall call(s, 0x10725a00, port);
    auto& c = call.cpu;
    call.save<14>();
    const Word at = c.r(3), pool = c.toc(-0x3f88), id = c.r(6), kind = c.r(7);
    call.push(0x80);
    const Word box = call.local(0xac);
    for (unsigned i = 0; i < 3; ++i) c.put32(box + i*4, c.r(8+i));
    Word column = c.u32(box+16), row = c.u32(box+20);
    const Word flags = c.u32(box+24), normal = c.u16(box+30), selected = c.u16(box+34);
    const Word style = c.u32(box+36), font = Word(c.i16(box+42)), ink = c.u16(box+46);
    const Word caption = c.u32(box+48), data = c.u32(box+52), action = c.u32(box+56);
    const Word parameter = c.u32(box+60), parent = Word(c.i16(box+66));
    c.set({{14, parameter}, {15, action}, {17, pool}, {18, data}, {19, ink}, {20, at}, {21, id},
           {22, kind}, {23, column}, {24, row}, {25, flags}, {26, normal}, {27, selected},
           {28, style}, {29, font}, {30, caption}, {31, parent}});
    c.put32(at, c.r(4));
    c.put32(at+4, c.r(5));
    c.put8(at+0x179, 0);
    const auto order = [&](Word first, Word back) {
        c.set(3, c.u32(first));
        if (c.i32(first) > c.i32(first+8) && (!(flags & 0x400) || (flags & 0x4000))) {
            call.args({first, first+8, 4});
            call.owned<try_modern_utils>(0x10745e00, back);
        }
    };
    order(box, 0x10725aa0);
    order(box+4, 0x10725ad0);
    c.put32(box, std::max(0, c.i32(box)));
    c.put32(box+4, std::max(0, c.i32(box+4)));
    const auto canvas = gui_canvas(s);
    c.put32(box+8, std::min(canvas.width - 1, c.i32(box+8)));
    c.put32(box+12, std::min(canvas.height - 1, c.i32(box+12)));
    const Word offset = parent * areaStride, text = at + 0x78;
    if (parent != ~Word{}) c.set(16, offset);
    if (parent != ~Word{} && c.i16(c.u32(at)+offset+0x20e) != -1) {
        call.args({text, pool, caption ? caption : pool+8});
        call.format(0x10725b70);
        const auto measure = [&](Word back) {
            call.graphics(0x1076d1e0, back, {font, text});
            return c.r(3)+15;
        };
        const Word width = Signed(measure(0x10725b7c)) > 125 ? measure(0x10725b94) : 125;
        const Word edge = c.u32(at)+offset+8;
        if (Signed(width) > c.i32(edge)) c.put32(edge, width);
        const Area area{c.u32(at)+offset};
        c.set({{4, area.at}, {5, offset+8}});
        if (c.u8(area.at+0xbb0) == 1) column = 0;
        else {
            const Word controls = c.u32(at+4), cursor = area.at+0xb78;
            Word last = 0;
            c.put16(cursor, 0);
            while (c.i16(cursor) < Signed(area.count(c))) {
                const Word next = Word(c.i16(cursor));
                c.put16(cursor, next+1);
                const Word index = area.index(c, next);
                if (index == ~Word{}) break;
                last = c.u32(controls + index*controlStride + 0x20);
            }
            const Word columns = c.u8(area.at+0xbb0);
            c.set({{5, ~Word{}}, {6, last}});
            // The quotient is discarded after multiplying it by the same
            // divisor. For zero columns that product is necessarily zero.
            const Word quotient = columns ? Word(divide_signed<4>(last+1, columns)) : 0;
            column = last+1 - quotient*columns;
        }
        const Word owner = c.u32(at)+offset, bottom = c.u32(owner+12);
        row = c.u8(owner+0xbb1);
        c.set({{4, owner}, {17, bottom}, {23, column}, {24, row}});
        call.graphics(0x1076d470, 0x10725c58, {font});
        const Word height = bottom + c.r(3)+6, areas = c.u32(at);
        c.put32(areas+offset+12, height);
        if (row & 1) c.put8(at+0x179, 1);
        c.set({{5, areas}, {6, height}});
        c.put8(c.u32(at)+offset+0xbb1, row+1);
    } else {
        call.args({text, caption ? caption : pool+8});
        call.string<0x1077dbf0>(0x10725cb8);
    }
    c.put16(at+0x68, id);
    c.put32(at+12, kind);
    for (Word i = 0; i < 16; i += 4) c.put32(at+0x10+i, c.u32(box+i));
    c.put32(at+0x20, column);
    c.put32(at+0x24, row);
    c.put32(at+0x28, c.u32(box));
    c.put32(at+0x2c, c.u32(box+8));
    c.put32(at+0x30, c.u32(box+4));
    c.put32(at+0x34, c.u32(box+12));
    c.put32(at+0x38, flags);
    c.put16(at+0x6a, normal);
    c.put16(at+0x6c, selected);
    c.put32(at+0x3c, style);
    c.put16(at+0x6e, font);
    c.put16(at+0x70, ink);
    c.put32(at+0x40, data);
    c.put32(at+0x44, ~Word{});
    c.put8(at+0x178, 0);
    c.put32(at+8, action);
    c.put32(at+0x48, parameter);
    c.put32(at+0x4c, 0);
    c.put16(at+0x72, parent);
    c.put16(at+0x74, 0xffff);
    c.put8(at+0x17a, 0);
    c.put32(at+0x50, c.u32(c.toc(-0x5c18)));
    c.put16(at+0x76, 0xffff);
    c.put32(at+0x5c, 0);
    c.put32(at+0x54, kind & 8 ? caption : 0);
    c.set({{3, kind}, {4, 0}, {5, ~Word{}}});
    call.record(kind & 8 ? kind & 16 : 0);
    if ((kind & 24) == 24) {
        c.set(3, text);
        call.string<0x1077dbd0>(0x10725da0);
        c.put32(at+0x44, c.r(3));
    }
    call.finish<14>(0x80, c.r(3));
}
} // namespace cm::aot::guio

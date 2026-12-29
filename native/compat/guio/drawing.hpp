#pragma once
#include "records.hpp"
#include "compat/display/sidebar.hpp"

namespace cm::aot::guio {
inline void selection(State& s, Port* port, bool on) {
    const Word entry = on ? 0x10726710 : 0x107267e0;
    ScreenCall call(s, entry, port);
    auto& c = call.cpu;
    call.begin<31>(0x40);
    const Word at = c.r(3);
    c.set(31, at);
    c.put8(at + 0x17a, on);
    c.put32(at + 0x50, c.u32(c.toc(-0x5c18)));
    const Word flags = c.u32(at + 0x38);
    c.set(3, flags);
    if (flags & 0x30) {
        const bool flat = c.u32(at+12) & 4;
        if (flat) c.set(3, c.u16(at+0x6a));
        if (!flat || c.r(3) != c.u16(at+0x6c)) {
            const Word image = c.u32(at+0x4c);
            c.set(5, image);
            if (image) call.graphics(0x1076b140, entry+0x70, {c.u32(at+16), c.u32(at+20), image});
            call.args({at, 0});
            call.owned<try_modern_guio>(0x10725ec0, entry+0x7c);
            call.flush(at+16, entry+0x90);
        }
    }
    const Word parent = Word(c.i16(at+0x72));
    c.compare(0, Signed(parent), -1);
    if (parent != ~Word{}) {
        const Word owner = c.u32(at), selected = owner + parent*areaStride + 0x210, id = Word(c.i16(at+0x68));
        c.set(4, owner);
        if (on) {
            c.set({{3, parent*areaStride}, {5, id}});
            c.put16(selected, id);
        } else {
            c.set({{3, Word(c.i16(selected))}, {5, parent*areaStride + 0x210}});
            c.compare(0, Signed(id), Signed(c.r(3)));
            if (id == c.r(3)) c.put16(selected, 0xffff);
        }
    }
    call.restore<31>(0x40);
}
inline void highlight(State& s, Port* port) { selection(s, port, true); }
inline void restore(State& s, Port* port) { selection(s, port, false); }

inline void setText(State& s, Port* port) {
    ScreenCall call(s, 0x107268c0, port);
    auto& c = call.cpu;
    call.save<26>();
    const Word at = c.r(3), caption = c.r(4), update = c.r(5), manager = c.toc(-0x7bb0);
    const Word pool = c.toc(-0x3f88), message = c.toc(-0x7ba8);
    c.set({{26, caption}, {27, message}, {28, pool}, {29, at}, {30, update}, {31, manager}});
    call.push(0x80);
    if (!caption) {
        compat::source_alert(call, pool, message, {0x22f, 0x40, 0x38, 0x10726904}, {12, 21, 34});
        c.set(3, c.toc(-0x7bac));
        c.put8(c.r(3), 0);
        return call.finish<26>(0x80, c.r(3));
    }
    if (c.u32(at+12) & 0x400) releaseImage(call, at, 0x10726968, 0x10726994);
    call.args({at+0x78, caption});
    call.string<0x1077dbf0>(0x107269a8);
    if (c.u32(at+12) & 8) {
        c.set(3, c.u32(at+0x54));
        if (c.r(3)) {
            c.set(4, at+0x78);
            call.string<0x1077dbf0>(0x107269c8);
        }
    }
    const Word page = manager + Word(c.i16(manager+0x2c58))*0x2c0;
    c.set(3, c.u32(page+0x24)+0x130000);
    const Word enabled = byte(c.u8(c.r(3)-0x56c0));
    call.record(enabled ? byte(update) : 0);
    if (enabled && byte(update)) {
        const Word image = c.u32(at+0x4c);
        c.set(5, image);
        if (image) {
            call.graphics(0x1076b140, 0x10726a08, {c.u32(at+16), c.u32(at+20), image});
            call.graphics(0x1076b7e0, 0x10726a10, {c.u32(at+0x4c)});
            c.put32(at+0x4c, 0);
        }
        call.args({at, 0});
        call.owned<try_modern_guio>(0x10725ec0, 0x10726a24);
        call.flush(at+16, 0x10726a38);
    }
    call.finish<26>(0x80, c.r(3));
}

struct Painter {
    ScreenCall& call;
    Cpu& c;
    Word at, inset;
    Word left() const { return c.u32(at+16); }
    Word top() const { return c.u32(at+20); }
    Word right() const { return c.u32(at+24); }
    Word bottom() const { return c.u32(at+28); }
    Word kind() const { return c.u32(at+12); }
    Word text() const { return at+0x78; }
    Word contrast() const {
        const Word ink = c.u16(c.r(15));
        return c.u16(at+0x6a) == ink ? c.u16(c.r(13)) : ink;
    }
    Word gap(Word glyph) const { return bottom()-top()+1-c.u8(glyph+1); }
    Word middle(Word glyph) const { return top()+inset+Word(Signed(gap(glyph))/2); }

    void arrow(Word glyph, Word lengthBack, Word back, bool reverse = false) {
        c.s.wr<1>(guest::reg::xer_ca, text() < at);
        Word length = 0;
        if (text()) {
            c.set(3, text());
            call.string<0x1077dbd0>(lengthBack);
            length = c.r(3);
        }
        const Word x = !length ? left()+inset+Word(Signed(right()-left()+1-c.u8(glyph))/2)
                     : reverse ? left()+inset+4 : right()+inset-4-c.u8(glyph);
        call.graphics(0x1076a790, back, {x, middle(glyph), c.r(19), glyph, gap(glyph)});
    }

    void submenu(Word id) {
        call.args({c.u32(at)+id*areaStride, call.local(0x50), call.local(0x4c)});
        call.owned<try_modern_area>(0x10714c30, 0x107260e4);
        c.set(19, contrast());
        const Word child = c.u32(at)+Word(c.i16(at+0x74))*areaStride;
        const Word x = c.u32(call.local(0x50)), y = c.u32(call.local(0x4c));
        const Word base = c.u32(child+4), edge = y+c.u32(child+12)-base;
        c.set({{3, child}, {4, top()}, {5, edge}, {6, base}});
        if (Signed(edge) < Signed(top())) {
            arrow(c.r(25), 0x10726138, 0x107261bc);
        } else if (Signed(y) > Signed(bottom())) {
            c.set(4, bottom());
            arrow(c.r(24), 0x107261dc, 0x10726260);
        } else {
            const Word far = x+c.u32(child+8)-c.u32(child);
            c.set({{3, far}, {4, c.u32(child)}, {5, x}});
            if (Signed(far) < Signed(left())) arrow(c.r(23), 0x10726294, 0x10726310, true);
            else if (Signed(x) > Signed(right())) arrow(c.r(22), 0x10726330, 0x107263b4);
        }
    }

    void marker(unsigned n, Word glyph, Word back) {
        if (c.i32(c.r(20)) != -1) {
            const Word buffer = call.local(0x48-4*n);
            call.args({buffer, c.r(17)+9, 43+n});
            call.format(back);
            call.graphics(0x1076e160, back+0x40, {left()+inset, top()+inset, right()+inset-4, bottom()+inset,
                          0x48, 0, c.u16(at+0x70), buffer, ~Word{}});
        } else {
            const Word x = right()+inset-4, width = c.u8(glyph);
            if (n == 2) c.set({{7, x}, {8, width}, {9, top()}});
            else c.set({{7, width}, {8, top()}});
            call.graphics(0x1076a790, back+(n == 2 ? 0x94 : 0x90),
                          {x-width, middle(glyph), c.u16(n == 2 ? c.toc(-0x7a74) : c.r(14)), glyph});
        }
    }

    void label() {
        Word end = ~Word{};
        if (kind() & 0x800) {
            Word i = 0;
            while (c.u8(text()+i) && c.u8(text()+i) != 1) ++i;
            if (c.u8(text()+i) == 1) {
                end = i;
                c.set(28, end);
                c.put8(text()+end, 0);
            }
        }
        call.graphics(0x1076e160, 0x107266e4, {left()+inset, top()+inset, right()+inset, bottom()+inset,
                      c.u32(at+0x3c), Word(c.i16(at+0x6e)), c.u16(at+0x70), text(), c.u32(at+0x44)});
        c.compare(0, Signed(end), -1);
        if (end != ~Word{}) {
            c.set(3, at+end);
            c.put8(text()+end, 1);
        }
    }
};

inline void draw(State& s, Port* port) {
    ScreenCall call(s, 0x10725ec0, port);
    auto& c = call.cpu;
    call.save<13>();
    const Word at = c.r(3), refresh = c.r(4), cache = c.toc(-0x5bec), refs = c.toc(-0x5bf0);
    const Word name = c.toc(-0x5bd0);
    c.set({{13, c.toc(-0x7bc8)}, {14, c.toc(-0x7bf4)}, {15, c.toc(-0x7bd4)}, {16, refresh},
           {17, c.toc(-0x3f88)}, {18, c.toc(-0x5bdc)}, {19, name}, {20, c.toc(-0x740c)},
           {21, c.toc(-0x5be0)}, {22, c.toc(-0x5bd8)}, {23, c.toc(-0x5bd4)}, {24, c.toc(-0x5c34)},
           {25, c.toc(-0x5c30)}, {26, c.toc(-0x5be4)}, {27, c.toc(-0x5be8)}, {28, ~Word{}},
           {29, cache}, {30, refs}, {31, at}});
    call.push(0xb0);
    Painter p{call, c, at, 0};
    if (c.u8(at+0x179)) {
        c.put8(at+0x179, 0);
        call.graphics(0x1076bb40, 0x10725f40, {c.u16(at+0x6a), 110, 0});
        c.put16(at+0x6a, c.r(3));
    }
    c.set(3, c.u32(at+0x4c));
    if (c.r(3) && byte(refresh)) {
        call.graphics(0x1076b7e0, 0x10725f5c);
        c.put32(at+0x4c, 0);
    }
    if (!(c.u32(at+0x38) & 16) && !c.u32(at+0x4c)) {
        call.graphics(0x1076b020, 0x10725f94, {p.left(), p.top(), p.right(), p.bottom(), 0});
        c.put32(at+0x4c, c.r(3));
    }
    if ((p.kind() & 0x400) && !c.u32(at+0x5c)) {
        call.args({name, p.text()});
        call.string<0x1077dc90>(0x10725fbc);
        if (!c.r(3) && c.u32(cache)) {
            c.put32(at+0x5c, c.u32(cache));
            c.set(3, Word(c.i16(refs)));
            c.put16(refs, c.r(3)+1);
        } else {
            call.graphics(0x1076b2f0, 0x10725ff0, {p.text(), 0});
            c.put32(at+0x5c, c.r(3));
            if (c.r(3) && !c.u16(refs)) {
                c.set(3, c.u32(cache));
                if (c.r(3)) call.graphics(0x1076b7e0, 0x1072601c);
                call.args({name, p.text()});
                c.put32(cache, c.u32(at+0x5c));
                call.string<0x1077dbf0>(0x10726030);
                c.put16(refs, 1);
            }
        }
    }
    if (const Word image = c.u32(at+0x5c)) {
        call.graphics(0x1076b140, 0x10726050, {p.left(), p.top(), image});
        const auto canvas = gui_canvas(s);
        if (!canvas.original()) draw_sidebar_background(s, at, canvas);
    }
    const bool selected = c.u8(at+0x17a);
    Word flags = c.u32(at+0x38);
    if (selected && (flags & 32) && !(p.kind() & 4)) flags |= 64;
    p.inset = flags & 64 ? 2 : 0;
    c.set({{29, p.inset}, {30, p.inset}});
    call.graphics(0x1076d6e0, 0x107260b4, {p.left(), p.top(), p.right(), p.bottom(), flags,
                  c.u16(at + (selected ? 0x6c : 0x6a)), c.u16(at+0x70)});
    const Word child = Word(c.i16(at+0x74));
    c.set(3, child);
    if (child != ~Word{} && !(p.kind() & 0x80)) p.submenu(child);
    if (p.kind() & 0x2000) {
        const Word glyph = c.r(18);
        const bool same = c.u16(at+0x6a) == c.u16(c.r(15));
        call.graphics(0x1076a790, same ? 0x10726414 : 0x10726420,
                      {p.left()+p.inset+4, p.middle(glyph), p.contrast(), glyph, p.gap(glyph), p.left()});
    }
    if (p.kind() & 0x4000) p.marker(0, c.r(21), 0x10726448);
    if (p.kind() & 0x20000) p.marker(1, c.r(26), 0x10726500);
    if (p.kind() & 0x40000) p.marker(2, c.r(27), 0x107265b8);
    c.set(3, p.kind());
    call.record(c.r(3) & 0x400);
    if (!(c.r(3) & 0x400)) p.label();
    call.finish<13>(0xb0, c.r(3));
}
} // namespace cm::aot::guio

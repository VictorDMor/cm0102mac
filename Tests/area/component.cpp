#include "../area_guio/component.hpp"
#include "compat/area/records.hpp"
#include "compat/area/drawing.hpp"

namespace cm::aot {
bool area_reference(State&, std::uint32_t, bool);
void area_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape area_shape(Word);
}
namespace cm::checks::screen {
Suite<area_reference> suite("AREA.CPP");

void records() {
    std::mt19937 rng(0x41524541);
    for (Word n = 0; n < 16; ++n) {
        auto s = input(0x10715650);
        Cpu c(*s);
        c.set(4, n & 1);
        c.put16(panel + 0x20c, rng());
        compare(suite, *s, area::convertColor);
        s->pc = 0x10714440;
        if (n & 1) c.put32(panel + 0x200, text);
        if (n & 2) c.put32(panel + 0xba8, text);
        if (n & 4) c.put32(active, panel + 0xb7c);
        compare(suite, *s, area::dispose);
        s->pc = 0x107145f0;
        c.put32(panel + 0x14, 10);
        c.put8(panel + 0xbb1, n);
        c.set(4, n < 8 ? n : rng());
        compare(suite, *s, area::setRow);
        s->pc = 0x107145b0;
        c.put8(panel + 0xbef, n & 1);
        c.put16(panel + 0xb76, n % 3);
        for (unsigned i = 0; i < 3; ++i) {
            c.put16(panel + 0x212 + i * 2, i);
            c.put32(cells + i * stride + 0x24, 3 + i * 3);
        }
        compare(suite, *s, area::firstRow);
        s->pc = 0x107144c0;
        c.set(4, n == 0 ? 0xffff : 3);
        c.put16(panel + 0xb74, n == 1 ? 1200 : n % 4);
        c.put32(panel + 0x18, n == 2 ? 0x80000 : 0);
        c.put32(panel + 0x10, 3);
        c.put32(cells + 3 * stride + 0x24, n == 7 ? 0 : n);
        compare(suite, *s, area::insert);
    }
}

void panels() {
    std::mt19937 rng(0x50414e45);
    for (Word n = 0; n < 36; ++n) {
        auto s = input(0x10713d10);
        Cpu c(*s);
        const Word count = n % 32;
        c.set({{4, panel}, {5, cells}, {6, 3}, {7, n & 1 ? 800u : ~Word{}}, {8, n & 1 ? 650u : 14u},
               {9, n & 1 ? 10u : 301u}, {10, n & 1 ? 32u : 712u}});
        const Word weights = n == 4 ? 0 : text;
        for (unsigned i = 0; i < 32; ++i) c.put8(text+i, 1+rng()%20);
        c.put32(stack+0x38, count);
        c.put32(stack+0x3c, weights);
        c.put32(stack+0x40, count);
        c.put32(stack+0x44, weights);
        c.put32(stack+0x48, n == 5 ? 0x80000 : 0);
        c.put32(stack+0x4c, rng());
        c.put32(stack+0x50, n == 6 ? 0 : ~Word{});
        compare(suite, *s, area::initialize);

        s->pc = 0x10713f70;
        compare(suite, *s, area::open, ServicesModel{0, n & 1 ? 54u : 32u, n & 2 ? 66u : 55u});
        s->pc = 0x10714ef0;
        constexpr Word positions[]{32, 55, ~Word{}, 900};
        c.set({{4, positions[n%4]}, {5, positions[(n/4)%4]}});
        compare(suite, *s, area::move);

        s->pc = 0x10714c30;
        constexpr Word flags[]{0, 0x100, 0x400000, 0x800000, 0x100000, 0x200000};
        c.set({{4, output}, {5, output+4}});
        c.put32(panel+0x18, flags[n%6]);
        if (n) c.put16(panel+0x20e, 0);
        c.put32(cell+0x10, n & 4 ? 410 : 40);
        c.put32(cell+0x14, n & 2 ? 490 : 100);
        c.put32(cell+0x1c, n & 2 ? 510 : 120);
        if (n >= 24) {
            c.put16(cell+0x72, 1);
            const Word parent = panel+0xbf0;
            c.put16(parent+0x20e, n==24 ? 0xffff : 1);
            c.put32(parent+0x18, n==25 ? 0x100 : 0);
            c.put32(parent, n&1 ? 20 : 250);
            c.put32(cells+stride+0x18, 120);
        }
        compare(suite, *s, area::position);
        s->pc = 0x10714630;
        c.put8(panel+0xbb0, n == 32 ? 31 : count);
        c.put8(panel+0xbb1, n == 31 ? 3 : n == 32 ? 31 : count);
        if (n == 33) c.put8(panel+0xbb1, 31);
        if (n == 34) c.put8(panel+0xbb1, 0);
        c.put32(panel+0x14, 10);
        c.put32(panel+0x18, n == 35 ? 0x80000 : n % 3 == 0 ? 16 : n%3-1);
        for (Word i = 0; i < 60; ++i) c.put8(panel+0xbb2+i, 1+rng()%8);
        compare(suite, *s, area::erase, ServicesModel{.reset = n == 9});
    }
}

void scrolling() {
    std::mt19937 rng(0x5343524c);
    // The initial -1 sentinel addresses the selection word before slot 0.
    // Supply different adjacent rows so a zero move has a defined stopping point.
    {
        auto s = input(0x10715340);
        Cpu c(*s);
        c.set(4, 0);
        c.put8(panel+0xbb1, 2);
        c.put16(panel+0xb74, 2);
        c.put16(panel+0xb76, 0xffff);
        c.put16(panel+0x210, 0);
        c.put16(panel+0x20e, 1);
        c.put32(cell+stride+0x24, 1);
        compare(suite, *s, area::scroll);
    }
    for (Word n = 0; n < 40; ++n) {
        auto s = input(0x10714a90);
        Cpu c(*s);
        c.put16(panel+0xb74, 8);
        c.put16(panel+0xb76, n%6);
        c.put32(panel+0x14, n&1 ? 80 : 10);
        c.put8(panel+0xbb0, 2);
        c.put8(panel+0xbb1, 3);
        constexpr Word initial[]{~Word{}, ~Word{1}, 0, 2, 95};
        c.put32(panel+0x1fc, initial[n%5]);
        for (Word i = 0; i < 8; ++i) {
            c.put16(panel+0x212+i*2, i);
            const Word item = cells + i*stride;
            c.put16(item+0x74, i == 3 ? 1 : 0xffff);
            c.put32(item+0x20, i%2);
            c.put32(item+0x24, i/2);
            c.put32(item+0x28, i&1 ? 70 : 0);
            c.put32(item+0x30, i&2 ? 80 : 0);
            c.put32(item+0x2c, rng()%250);
            c.put32(item+0x34, rng()%180);
        }
        c.set({{4, 2}, {5, 8}});
        compare(suite, *s, area::layoutScroll);
        s->pc = 0x10715110;
        c.put8(panel+0xbef, n%4 != 0);
        c.put8(panel+0xbac, n%3);
        c.put32(panel+0xba8, n%3 ? 0 : text);
        compare(suite, *s, area::drawScroll);
        s->pc = 0x10715340;
        c.put32(panel+0x200, n%3 ? 0 : text);
        c.set(4, n%7 - 3);
        if (n == 1) c.put16(panel+0xb74, 0);
        if (n == 2) c.put8(panel+0xbb1, 0);
        compare(suite, *s, area::scroll);
        s->pc = 0x10714000;
        c.put8(panel+0xbee, n%4 != 2);
        if (n%7 == 0) c.put16(panel+0xb76, 0xffff);
        compare(suite, *s, area::close);
        s->pc = 0x10714110;
        c.put32(panel+0x18, n%5 == 0 ? 0x80000 : 0);
        c.set(4, (n>>1)&1);
        if (n&4) c.put16(panel+0x20e, 0);
        compare(suite, *s, area::draw);
    }
}

// The unrolled weight sum runs only for n >= 9. n-9 cannot be
// negative there, and 8*floor((n-1)/8) can never exceed n-1.
bool canTake(Word pc) {
    return pc != 0x1071481c && pc != 0x10714880 && pc != 0x10714964 && pc != 0x107149c8;
}

void run() {
    records();
    panels();
    {
        // The generated adaptive hooks also change popup direction and movement.
        Scope<GuiCanvas(const State&)> canvas(adaptive_gui_canvas_probe, wideCanvas);
        panels();
    }
    scrolling();
    for (Word n : {0, 1}) {
        auto s = input(0x10714a90);
        Cpu c(*s);
        c.set({{4, 2}, {5, 8}});
        c.put8(panel+0xbb1, 2);
        c.put32(panel+0x14, n ? 1 : ~Word{});
        c.put32(panel+0x1fc, ~Word{});
        division(suite, *s, area::layoutScroll);
        s->pc = 0x10714630;
        c.put32(panel+0x14, 0);
        c.put8(panel+0xbb0, 2);
        c.put8(panel+(n ? 0xbb2 : 0xbd0), 1);
        division(suite, *s, area::erase);
    }
    summary(suite, area_shape, canTake, {15, 1602, 1602, 124, 244, 77});
}
} // namespace cm::checks::screen
int main() try {
    cm::checks::screen::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

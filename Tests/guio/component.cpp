#include "../area_guio/component.hpp"
#include "compat/guio/records.hpp"
#include "compat/guio/drawing.hpp"

namespace cm::aot {
bool guio_reference(State&, std::uint32_t, bool);
void guio_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape guio_shape(Word);
}
namespace cm::checks::screen {
Suite<guio_reference> suite("GUIO.CPP");

void records() {
    std::mt19937 rng(0x4755494f);
    for (Word n = 0; n < 16; ++n) {
        auto s = input(0x10726ae0);
        Cpu c(*s);
        c.set({{4, n >= 8}, {5, n}});
        for (Word offset : {0x6a, 0x6c, 0x70}) c.put16(cell + offset, rng());
        compare(suite, *s, guio::convertColors);
        s->pc = 0x10726a50;
        if (n & 1) c.put32(cell + 0x4c, text);
        if (n & 2) c.put32(cell + 0x5c, text + 4);
        compare(suite, *s, guio::dispose, ServicesModel{n & 4});
        s->pc = 0x10725dc0;
        for (unsigned i = 0; i < 19; ++i) {
            const auto at = output + i * 4;
            if (i < 7) c.set(i + 4, at);
            else c.put32(stack + 0x38 + (i - 7) * 4, at);
        }
        if (n & 1) c.put16(cell + 0x72, 0);
        if (n & 2) c.put16(panel + 0x20e, 1);
        compare(suite, *s, guio::describe);
    }
}

void controls() {
    std::mt19937 rng(0x4755494f);
    for (Word n = 0; n < 48; ++n) {
        auto s = input(0x10725a00);
        Cpu c(*s);
        constexpr Word types[]{0, 8, 24, 0x404, 0x408, 0x400, 4};
        const Word kind = types[n%7];
        constexpr Word styles[]{0, 16, 32, 0x400, 0x4400};
        const Word flags = styles[n%5], caption = n&1 ? text : 0;
        c.set({{4, panel}, {5, cells}, {6, n}, {7, kind}, {8, n&2 ? 890u : ~Word{}},
               {9, n&2 ? 720u : 0u}, {10, n&2 ? 6u : 810u}});
        for (Word i = 0; i < 14; ++i) c.put32(stack+0x38+i*4, rng());
        c.put32(stack+0x38, n&2 ? 28 : 610);
        c.put32(stack+0x44, flags);
        c.put32(stack+0x5c, caption);
        c.put32(stack+0x6c, n%6 == 0 ? ~Word{} : 0);
        if (n >= 10) c.put16(panel+0x20e, 0);
        c.put8(panel+0xbb0, n&2 ? 3 : 1);
        c.put8(panel+0xbb1, n%4);
        c.put16(panel+0xb74, n%3);
        c.put16(panel+0x212, n%5 ? 1 : 0xffff);
        c.put16(panel+0x214, 2);
        c.put32(cells + stride + 0x20, 1);
        c.put32(cells + stride*2 + 0x20, 2);
        compare(suite, *s, guio::initialize, ServicesModel{.width = n&4 ? 300u : 16u});

        c.put32(cell+12, kind);
        c.put32(cell+0x38, flags);
        if (n&1) c.put16(cell+0x72, 0);
        if (n&2) c.put16(cell+0x6c, 3);
        if (n&4) c.put16(panel+0x210, 7);
        if (n&8) c.put32(cell+0x4c, text+8);
        s->pc = 0x10726710;
        compare(suite, *s, guio::highlight);
        s->pc = 0x107267e0;
        compare(suite, *s, guio::restore);
        s->pc = 0x107268c0;
        c.set({{4, n ? text : 0}, {5, n&1}});
        c.put8(active+16, (n>>1)&1);
        if (n&4) c.put32(cell+0x5c, text+4);
        if (n&8) c.put32(cell+0x54, output);
        compare(suite, *s, guio::setText, ServicesModel{n&1});
    }
}

void painting() {
    std::mt19937 rng(0x5041494e);
    for (Word n = 0; n < 64; ++n) {
        auto s = input(0x10725ec0);
        Cpu c(*s);
        constexpr Word directions[][2]{{260, 1}, {275, 241}, {10, 201}, {390, 210}, {250, 203}};
        const auto& pos = directions[n%5];
        Word kind = n&1 ? 0x66000 : 0;
        if (n&2) kind |= 4;
        if (n&4) kind |= 0x800;
        if (n%7 == 0) kind |= 0x80;
        if (n >= 32) kind |= 0x400;
        c.set(4, n&2);
        c.put32(cell+12, kind);
        c.put32(cell+0x38, ((n&1)<<4) | ((n&4)<<3) | ((n&16)<<2));
        c.put32(cell+0x4c, n&4 ? text+16 : 0);
        c.put32(cell+0x5c, n&8 ? text+24 : 0);
        c.put32(cell+0x78, n&8 ? 0x61420143 : 0x61420000);
        if (n%11) c.put16(cell+0x74, 0);
        c.put8(cell+0x179, n&4);
        c.put8(cell+0x17a, n&8);
        c.put16(cell+0x6a, n&2 ? c.u16(c.toc(-0x7bd4)) : rng());
        c.put16(cell+0x70, rng());
        c.put32(c.toc(-0x740c), n&2 ? 0 : ~Word{});
        c.put16(c.toc(-0x5bf0), n&4 ? 1 : 0);
        c.put32(c.toc(-0x5bec), n&2 ? text+32 : 0);
        compare(suite, *s, guio::draw, ServicesModel{n&1, pos[0], pos[1], n&1 ? 0u : 5u, 116, n%6 ? text+48 : 0});
    }
}

// All four directions test whether the inline label address is null.
// A mapped control with a 256-byte inline label cannot end at address 0.
bool canTake(Word pc) {
    return pc != 0x1072612c && pc != 0x107261d0 && pc != 0x10726288 && pc != 0x10726324;
}

void sidebar() {
    auto s = input(0x10725ec0);
    Cpu c(*s);
    constexpr Word image = text + 0x80, pixels = text + 0x100, screen = fixture + 0x10000;
    const auto canvas = wideCanvas(*s);
    const Word pitch = 2 * canvas.width;
    s->memory.map(screen, pitch * canvas.height);
    c.put16(toc - 0x3566, pitch);
    c.put32(toc - 0x3564, screen);
    c.put32(cell + 0xc, 0x400);
    c.put32(cell + 0x10, 0);
    c.put32(cell + 0x14, 0);
    c.put32(cell + 0x18, 89);
    c.put32(cell + 0x1c, canvas.height - 1);
    c.put32(cell + 0x5c, image);
    c.put32(image, 2);
    c.put32(image + 4, 2);
    c.put32(image + 12, pixels);
    c.put32(pixels, 0x01234567);
    c.put32(pixels + 4, 0x89abcdef);
    compare(suite, *s, guio::draw, [=](State& state, Word target, unsigned n) {
        if (target == 0x1076d6e0) {
            Cpu cpu(state);
            require(cpu.u16(screen) == 0x0123 && cpu.u16(screen + 178) == 0x4567 &&
                    cpu.u16(screen + pitch * (canvas.height - 1)) == 0x89ab &&
                    cpu.u16(screen + 180) == 0, "Sidebar coverage");
        }
        return ServicesModel{}(state, target, n);
    });
}

void run() {
    records();
    controls();
    {
        Scope<GuiCanvas(const State&)> canvas(adaptive_gui_canvas_probe, wideCanvas);
        controls();
        sidebar();
    }
    painting();
    auto s = input(0x10725a00);
    Cpu c(*s);
    c.set({{4, panel}, {5, cells}, {6, 1}, {7, 0}, {8, 0}, {9, 0}, {10, 24}});
    c.put16(panel+0x20e, 0);
    compare(suite, *s, guio::initialize);
    summary(suite, guio_shape, canTake, {8, 1132, 1132, 104, 204, 62});
}
} // namespace cm::checks::screen
int main() try {
    cm::checks::screen::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

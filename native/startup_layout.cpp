#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "ui_kit_screen.hpp"
#include "gui_guest_scope.hpp"
#include "start_screen.hpp"
#include <array>

namespace cm::aot {
void layout_startup(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    int body = -1;
    for (unsigned i = 0; i < grids; ++i)
        if (screen.rect(screen.grid(i)) == ScreenRect{110,145,780,535} && c.u32(screen.grid(i) + 0x18) == 1 &&
            screen.columns(screen.grid(i)) == 2 && screen.rows(screen.grid(i)) == 6) body = int(i);
    if (body < 0) return;

    const ScreenLayout shell{canvas};
    // Victor's plan (start_screen.hpp): the hero column and the grouped side column, from one geometry that the
    // host's additions (labels, Continue, the competition editor's button) share.
    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    const auto g = start_screen::geometry(canvas, start_screen::prepare_continue(s));
    screen.write(screen.grid(body), g.area);
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = screen.control(i);
        if (c.i16(control + 0x72) == body) {
            const auto box = start_screen::choice_box(g, start_screen::choice_at(c.i32(control + 0x20), c.i32(control + 0x24)));
            if (box.width() <= 0) continue;
            c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right);
            c.put32(control + 0x30, box.top); c.put32(control + 0x34, box.bottom);
        } else if (c.i16(control + 0x72) < 0) {
            // Shared header helpers already use the canvas in production;
            // also accept a previously built classic screen.
            const auto before = screen.rect(control + 0x10);
            if (before == ScreenRect{100,10,790,70}) screen.write(control + 0x10, shell.title());
            else if (before == ScreenRect{100,80,790,125}) screen.write(control + 0x10, shell.subtitle());
        }
    }
    screen.measure(screen.grid(body));
    screen.publish(screen.grid(body));
    // The footer (Atrás, Seguinte) is always disabled here: it goes, an empty grid with no cells to draw or hit.
    for (unsigned i = 0; i < grids; ++i) {
        const auto before = screen.rect(screen.grid(i));
        if ((before != shell.footer() && before != ScreenRect{100,555,790,590}) ||
            screen.columns(screen.grid(i)) != 2 || screen.rows(screen.grid(i)) != 1) continue;
        screen.write(screen.grid(i), ScreenRect{0, 0, 0, 0});
        for (unsigned k = 0; k < controls; ++k)
            if (c.i16(screen.control(k) + 0x72) == int(i)) {
                const auto control = screen.control(k);
                for (const unsigned offset : {0x10u, 0x14u, 0x18u, 0x1cu, 0x28u, 0x2cu, 0x30u, 0x34u}) c.put32(control + offset, 0);
            }
    }
}
}

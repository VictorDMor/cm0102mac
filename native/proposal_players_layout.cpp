#include "paged_screen_layout.hpp"

namespace cm::aot {
// Add Player to Proposal (TRANSFER_SCREENS' player picker for an offer's exchange, builder 0x10054810, opener 0x100546e0(offer) from the
// proposal handler's action 0x19): the club's squad two players side by side in an eight-column table at 110,210-780,535 (flag,
// number, name and position twice), the View and Sort menus in a two-column grid at 110,145-360,165, the position filter
// and a heading above the table, the subtitle as a one-column grid at 100,80-790,125 and Back/Submit under it.
// The table and footer follow the shared table recipe with the two name columns sharing the extra width; here the menus' grid
// keeps the panel's left edge, and the subtitle grid follows the canvas like the other screens' subtitle (its text bounds stay
// centered in it).
void layout_proposal_players(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    constexpr ScreenRect panel_box{110, 210, 780, 535}, menus_box{110, 145, 360, 165}, subtitle_box{100, 80, 790, 125};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    int table = -1, menus = -1, subtitle = -1;
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if (box == panel_box && screen.columns(grid) == 8) { if (table >= 0) return; table = int(i); }
        else if (box == menus_box && screen.columns(grid) == 2 && screen.rows(grid) == 1) { if (menus >= 0) return; menus = int(i); }
        else if (box == subtitle_box && screen.columns(grid) == 1 && screen.rows(grid) == 1) { if (subtitle >= 0) return; subtitle = int(i); }
    }
    if (table < 0 || menus < 0 || subtitle < 0) return;
    paged_screen::layout_table_screen(s, display, canvas, panel_box, 8, false, 0b01000100);
    const auto panel = screen.rect(screen.grid(unsigned(table)));
    // The shared recipe leaves the table where it was when it declines (no footer, too many rows): nothing else moves then.
    if (panel == panel_box) return;

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    const ScreenLayout shell{canvas};
    const int lead = panel.left - panel_box.left;
    {
        const auto grid = screen.grid(unsigned(menus));
        screen.write(grid, {menus_box.left + lead, menus_box.top, menus_box.right + lead, menus_box.bottom});
        screen.measure(grid);
        screen.publish(grid);
    }
    {
        const auto grid = screen.grid(unsigned(subtitle));
        const int centered = (shell.subtitle().right - subtitle_box.right) / 2;
        for (unsigned i = 0; i < controls; ++i) {
            const auto at = screen.control(i);
            if (c.i16(at + 0x72) != subtitle || !c.i32(at + 0x28) || !c.i32(at + 0x2c)) continue;
            c.put32(at + 0x28, c.i32(at + 0x28) + centered); c.put32(at + 0x2c, c.i32(at + 0x2c) + centered);
        }
        screen.write(grid, shell.subtitle());
        screen.measure(grid);
        screen.publish(grid);
    }
}
}

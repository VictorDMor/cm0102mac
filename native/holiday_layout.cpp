#include "holiday_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
namespace {
constexpr ScreenRect panel_box{110, 145, 780, 535}, list_box{130, 250, 760, 535}, intro_box{110, 165, 780, 200},
                     footer_box_classic{100, 555, 790, 590};
}

HolidayGeometry holiday_geometry(GuiCanvas canvas, unsigned buttons) {
    HolidayGeometry g;
    g.dialog = ui::dialog(canvas, {panel_box.top, panel_box.height(), ui::token::dialog_cap, {buttons, 0, 0}});
    const auto& panel = g.dialog.panel;
    g.list = {panel.left + (list_box.left - panel_box.left), list_box.top, panel.right - (panel_box.right - list_box.right), list_box.bottom};
    g.lead = panel.left - panel_box.left;
    g.trail = panel.right - panel_box.right;
    return g;
}

// Holiday (builder 0x101c9eb0, opener 0x101c9e70, the Manager menu's "Go on holiday"): a panel at
// 110,145-780,535 with an intro paragraph above a one-column list of thirteen rows at 130,250-760,535 (seven
// settings, each a text and a link that carries its current value, in two groups), and a Yes/No footer. The
// original builder keeps every text, link and command; this pass turns it into a kit dialog (ui_kit.hpp): the panel
// centered under the title bars and at most 800 wide, the settings' text and their links carried with its left edge (a
// full line follows its right edge), and the footer's buttons as one row of equal cells right-aligned under the panel.
// The rows keep their height, so the panel keeps its classic height.
// In calendar mode (holiday_return.hpp) the list is a grid of seven columns and the footer holds three buttons: the grid
// keeps its classic top and bottom and takes the panel's width in seven equal columns (the kit's `grid` checks them).
void layout_holiday(State& s, std::uint32_t display, GuiCanvas canvas) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    // Binding: read-only. Any decline leaves the screen as the builder made it.
    const ui::GridSlot slots[]{
        {"panel", panel_box, 1, 1, 1}, {"list", list_box, 1, 7, 0}, {"footer", footer_box_classic, 2, 3, 1}};
    int found[3];
    const char* const screen_name = "holiday";
    if (const auto decline = ui::bind_grids(screen, slots, found)) return ui::note_decline(screen_name, decline);
    const int panel = found[0], list = found[1], footer = found[2];
    const unsigned list_columns = screen.columns(screen.grid(list));
    if (list_columns != 1 && list_columns != 7) return ui::note_decline(screen_name, {"columns", "list"});
    const auto list_grid = screen.grid(list);
    const unsigned rows = screen.rows(list_grid);
    // A scrollbar narrows the column and is not ours to move; keep that state as built.
    if (!rows || rows > 30) return ui::note_decline(screen_name, {"rows", "list"});
    if (c.u8(list_grid + 0xbef)) return ui::note_decline(screen_name, {"scrollbar", "list"});
    // The title and subtitle are the shell's (already at this canvas's width, or still classic) and the intro is ours.
    const ScreenLayout shell{canvas}, classic{GuiCanvas{}};
    const ScreenRect kept[]{shell.title(), shell.subtitle(), classic.title(), classic.subtitle(), intro_box};
    if (const auto decline = ui::bind_standalone(screen, kept)) return ui::note_decline(screen_name, decline);

    // Geometry: pure, and checked before the first write.
    const unsigned buttons = screen.columns(screen.grid(footer));
    const auto g = holiday_geometry(canvas, buttons);
    if (!g.dialog.fits) return ui::note_decline(screen_name, {"canvas too small", "dialog"});
    if (const auto reason = ui::problem(g.dialog, canvas); !reason.empty()) return ui::note_decline(screen_name, {reason, "dialog"});
    // The calendar: seven equal day columns by its rows, in the list's rectangle (AutoGrid divides it, the columns flagged equal).
    if (list_columns == 7)
        if (const auto reason = ui::problem(ui::grid(g.list, {.rows = rows, .columns = 7, .row_min = 21, .column_min = 60}), canvas); !reason.empty())
            return ui::note_decline(screen_name, {reason, "calendar"});
    const unsigned controls = ui::control_count(screen);

    // Commit.
    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72), left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        if (owner == list) {
            // A full line follows the list's right edge; a link measured to its words keeps its width.
            if (left && right) {
                c.put32(at + 0x28, left + g.lead);
                c.put32(at + 0x2c, right >= list_box.right - 10 ? right + g.trail : right + g.lead);
            }
        } else if (owner < 0 && screen.rect(at + 0x10) == intro_box && left == intro_box.left && right == intro_box.right) {
            // The intro paragraph spans the panel.
            screen.write(at + 0x10, ScreenRect{g.dialog.panel.left, intro_box.top, g.dialog.panel.right, intro_box.bottom});
            c.put32(at + 0x28, g.dialog.panel.left); c.put32(at + 0x2c, g.dialog.panel.right);
        }
    }
    commit.grid(screen.grid(panel), g.dialog.panel);
    // The calendar's seven columns are equal, as the footer's cells are.
    commit.grid(list_grid, g.list, list_columns == 7);
    commit.button_row(unsigned(footer), g.dialog.row, controls);
}
}

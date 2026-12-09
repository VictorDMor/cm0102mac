#include "paged_screen_layout.hpp"

namespace cm::aot {
// "Last meetings" between two clubs (builder 0x10041550, opener 0x100413b0(club, club), the club screen's head-to-head view):
// a toolbar row (a view menu on the left and a filter menu on the right, standalone controls), a small summary table of eleven
// columns (position, name and the played/won/drawn/lost/for/against/points counts) of three rows at 110,170-780,249, the table of
// meetings of seven columns and fifteen rows at 110,254-780,535 and the Back/Next footer. The summary has one column AutoGrid
// measured as empty. The original builder keeps every text, link, row and command; this pass makes both tables one panel
// centered under the title bars and at most 960 wide, the summary at its own height and the meetings taking the extra height
// (their rows no taller than 28 pixels), the widest column of each table taking the extra width, the toolbar menus following
// the panel's edges and the Back/Next buttons right-aligned to it. It declines (classic geometry) any other arrangement.
void layout_head_to_head(State& s, std::uint32_t display, GuiCanvas canvas) {
    using namespace paged_screen;
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "head to head";
    constexpr ScreenRect summary_box{110, 170, 780, 249}, meetings_box{110, 254, 780, 535};
    const ScreenLayout shell{canvas};
    int summary = -1, meetings = -1, footer = -1;
    // The meetings' table and the footer bind like any paged table; the summary over it is the one other grid.
    if (const auto decline = bind_table(screen, shell, meetings_box, [&](std::uint32_t grid) { return screen.columns(grid) == 7; }, meetings, footer))
        return ui::note_decline(name, decline);
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        if (screen.rect(grid) != summary_box || screen.columns(grid) != 11) continue;
        if (summary >= 0) return ui::note_decline(name, {"ambiguous", "summary"});
        summary = int(i);
    }
    if (summary < 0) return ui::note_decline(name, {"missing", "summary"});
    const auto summary_grid = screen.grid(unsigned(summary)), meetings_grid = screen.grid(unsigned(meetings));
    const unsigned rows = screen.rows(meetings_grid);
    if (!rows || rows > 30 || screen.rows(summary_grid) > 8) return ui::note_decline(name, {"rows", "tables"});
    const auto t = table_for(canvas, meetings_box, rows);
    if (const auto reason = ui::problem(t, canvas); !reason.empty()) return ui::note_decline(name, {reason, "table"});
    const auto& meetings_panel = t.panel;
    const ScreenRect summary_panel{meetings_panel.left, summary_box.top, meetings_panel.right, summary_box.bottom};

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    // Read the columns the builder's rectangle produced, not the ones a previous pass left behind.
    screen.measure(summary_grid);
    screen.measure(meetings_grid);
    ColumnMap summary_map, meetings_map;
    if (!summary_map.read(c, screen, summary_grid, summary_box.width(), summary_panel, 0, true) ||
        !meetings_map.read(c, screen, meetings_grid, meetings_box.width(), meetings_panel)) return ui::note_decline(name, {"columns", "tables"});
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72);
        if (owner != summary && owner != meetings) continue;
        const auto& map = owner == summary ? summary_map : meetings_map;
        const auto& panel = owner == summary ? summary_panel : meetings_panel;
        const auto& box = owner == summary ? summary_box : meetings_box;
        if (c.i32(at + 0x28) || c.i32(at + 0x2c)) {
            // Text with measured bounds stays centered in its table.
            const int center = (panel.left + panel.right - box.left - box.right) / 2;
            c.put32(at + 0x28, c.i32(at + 0x28) + center); c.put32(at + 0x2c, c.i32(at + 0x2c) + center);
            continue;
        }
        const unsigned column = c.u32(at + 0x20);
        if (column >= map.count()) continue;
        const auto [first, last] = map.cell(column);
        c.put32(at + 0x28, first); c.put32(at + 0x2c, last);
    }
    // The menus above the tables keep their side of the panel (the subtitle follows the shell).
    move_chrome(screen, c, controls, shell, summary_box, summary_panel);
    commit.grid(summary_grid, summary_panel);
    commit.grid(meetings_grid, meetings_panel);
    commit.button_row(unsigned(footer), t.row, controls);
}
}

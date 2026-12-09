#include "paged_screen_layout.hpp"
#include "gui_guest_scope.hpp"

namespace cm::aot {
// FIFA World Rankings (builder 0x100745f0): a four-column table of sixteen rows (rank, nation, confederation,
// points), a pager above its right edge and the Back/Next footer. The original builder keeps every text, link
// and command, including the page and confederation it shows; this pass moves the table, the pager and the
// footer, and lets only the nation column take the extra width.
void layout_world_rankings(State& s, std::uint32_t display, GuiCanvas canvas) {
    using namespace paged_screen;
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "world rankings";
    constexpr ScreenRect panel_box{110, 170, 780, 535};
    const ScreenLayout shell{canvas};
    int table = -1, footer = -1;
    if (const auto decline = bind_table(screen, shell, panel_box, [&](std::uint32_t grid) { return screen.columns(grid) == 4; }, table, footer))
        return ui::note_decline(name, decline);
    const unsigned controls = ui::control_count(screen);
    const auto table_grid = screen.grid(table);
    const unsigned rows = screen.rows(table_grid);
    // A scrollbar would change the column widths measured below; the pages of this table never have one.
    if (!rows || rows > 30) return ui::note_decline(name, {"rows", "table"});
    if (c.u8(table_grid + 0xbef)) return ui::note_decline(name, {"scrollbar", "table"});
    const auto t = table_for(canvas, panel_box, rows);
    if (const auto reason = ui::problem(t, canvas); !reason.empty()) return ui::note_decline(name, {reason, "table"});
    const auto& panel = t.panel;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    // Read the columns the builder's rectangle produced, not the ones a previous pass left behind.
    screen.measure(table_grid);
    ColumnMap columns;
    if (!columns.read(c, screen, table_grid, panel_box.width(), panel)) return ui::note_decline(name, {"columns", "table"});
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != table || c.i32(at + 0x28) || c.i32(at + 0x2c)) continue;
        const unsigned column = c.u32(at + 0x20);
        if (column >= columns.count()) continue;
        const auto [first, last] = columns.cell(column);
        c.put32(at + 0x28, first); c.put32(at + 0x2c, last);
    }
    move_chrome(screen, c, controls, shell, panel_box, panel);
    commit.grid(table_grid, panel);
    commit.button_row(unsigned(footer), t.row, controls);
}
}

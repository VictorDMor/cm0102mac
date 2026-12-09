#include "paged_screen_layout.hpp"
#include "gui_guest_scope.hpp"

namespace cm::aot {
// Manager Statistics (builder 0x101c4460): a table of sixteen rows (rank, manager, club, status) for the
// nation chosen in the menu under the subtitle, a pager above its right edge and the Back/Next footer.
// Nations without statistics build a one-column table holding one centered message. The original builder
// keeps every text, link, command and menu; this pass moves the table, the chosen-nation control, the
// pager and the footer, and lets only the manager column take the extra width.
void layout_manager_statistics(State& s, std::uint32_t display, GuiCanvas canvas) {
    using namespace paged_screen;
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "manager statistics";
    constexpr ScreenRect panel_box{110, 170, 780, 535};
    const ScreenLayout shell{canvas};
    int table = -1, footer = -1;
    if (const auto decline = bind_table(screen, shell, panel_box, [&](std::uint32_t grid) { return screen.columns(grid) == 4 || screen.columns(grid) == 1; }, table, footer))
        return ui::note_decline(name, decline);
    const unsigned controls = ui::control_count(screen);
    const auto table_grid = screen.grid(table);
    const unsigned rows = screen.rows(table_grid);
    // A scrollbar would change the column widths measured below; these pages never have one.
    if (!rows || rows > 30) return ui::note_decline(name, {"rows", "table"});
    if (c.u8(table_grid + 0xbef)) return ui::note_decline(name, {"scrollbar", "table"});
    const auto t = table_for(canvas, panel_box, rows);
    if (const auto reason = ui::problem(t, canvas); !reason.empty()) return ui::note_decline(name, {reason, "table"});
    const auto& panel = t.panel;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    screen.measure(table_grid);
    ColumnMap columns;
    if (!columns.read(c, screen, table_grid, panel_box.width(), panel)) return ui::note_decline(name, {"columns", "table"});
    const int center = (panel.left + panel.right - panel_box.left - panel_box.right) / 2;
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != table) continue;
        const int left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        if (left && right) {
            // The empty-table message is centered text with measured bounds.
            c.put32(at + 0x28, left + center); c.put32(at + 0x2c, right + center);
            continue;
        }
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

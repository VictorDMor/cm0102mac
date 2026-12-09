#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
void paged_screen::layout_table_screen(State& s, std::uint32_t display, GuiCanvas canvas, ScreenRect panel_box, unsigned columns, bool or_message,
                                       unsigned grow_mask, bool pager_band) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "table screen";
    const ScreenLayout shell{canvas};
    int table = -1, footer = -1;
    if (const auto decline = bind_table(screen, shell, panel_box, [&](std::uint32_t grid) {
            return screen.columns(grid) == columns || (or_message && screen.columns(grid) == 1); }, table, footer))
        return ui::note_decline(name, decline);
    const unsigned controls = ui::control_count(screen);
    const auto table_grid = screen.grid(table);
    const unsigned rows = screen.rows(table_grid);
    if (!rows || rows > 30) return ui::note_decline(name, {"rows", "table"});
    const auto t = table_for(canvas, panel_box, rows);
    if (const auto reason = ui::problem(t, canvas); !reason.empty()) return ui::note_decline(name, {reason, "table"});
    const auto& panel = t.panel;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    // Read the columns the builder's rectangle produced, not the ones a previous pass left behind.
    screen.measure(table_grid);
    ColumnMap map;
    if (!map.read(c, screen, table_grid, panel_box.width(), panel, grow_mask)) return ui::note_decline(name, {"columns", "table"});
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != table) continue;
        // A link that spans its whole row (Manager Status) keeps spanning the panel.
        if (c.i32(at + 0x28) <= panel_box.left && c.i32(at + 0x2c) >= panel_box.right && c.i32(at + 0x28) && c.i32(at + 0x2c)) {
            c.put32(at + 0x28, panel.left); c.put32(at + 0x2c, panel.right);
            continue;
        }
        if (c.i32(at + 0x28) || c.i32(at + 0x2c)) {
            // Centered text with measured bounds (an empty table's message) stays centered in the panel.
            const int center = (panel.left + panel.right - panel_box.left - panel_box.right) / 2;
            c.put32(at + 0x28, c.i32(at + 0x28) + center); c.put32(at + 0x2c, c.i32(at + 0x2c) + center);
            continue;
        }
        const unsigned column = c.u32(at + 0x20);
        if (column >= map.count()) continue;
        const auto [first, last] = map.cell(column);
        c.put32(at + 0x28, first); c.put32(at + 0x2c, last);
    }
    move_chrome(screen, c, controls, shell, panel_box, panel, pager_band);
    commit.grid(table_grid, panel);
    commit.button_row(unsigned(footer), t.row, controls);
}

// Screens that are one table at the classic content rectangle (110,145 or 110,170 to 780,535) under the subtitle, with
// an optional menu above it, and the Back/Next footer: the awards of the game (AWARD_SCREENS.CPP: the list of an award across
// the seasons, builder 0x10000180, opened with an award of a competition from the Competitions menu or the competition
// screen, with the Ver menu under the subtitle, a table of the winners per season or, while nobody has won it, one centered
// message; and the nominees of an award, builder 0x100026d0, opened from an award's row: a three-column table of players with
// their clubs) and the friendly tour's invited clubs (builder 0x10048450, opener 0x10048330: a four-column table with an
// "invite another" button above its right edge). This pass reads how many columns the builder gave the table (the kind of
// award decides it) and hands the screen to the shared table recipe, which moves the table and the footer, carries the Ver menu to its side of the
// panel, keeps a scrollbar's gutter and lets only the widest column take the extra width. The original builders keep
// every text, link and command. The list's kinds with several columns were not exercised by a capture (nobody has won
// an award in the January 2002 world); a table the recipe cannot read (more than eight columns, an empty column) stays
// as built.
void layout_paged_table(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const unsigned grids = ui::grid_count(screen);
    for (const int top : {145, 170}) {
        const ScreenRect panel_box{110, top, 780, 535};
        unsigned columns = 0, found = 0;
        for (unsigned i = 0; i < grids; ++i)
            if (screen.rect(screen.grid(i)) == panel_box) { columns = screen.columns(screen.grid(i)); ++found; }
        if (found != 1) continue;
        paged_screen::layout_table_screen(s, display, canvas, panel_box, columns, columns == 1);
        return;
    }
}
}

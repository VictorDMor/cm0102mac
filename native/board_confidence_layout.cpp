#include "paged_screen_layout.hpp"
#include "gui_guest_scope.hpp"

namespace cm::aot {
// Board Confidence (builder 0x101c8fb0): a one-column panel of sixteen rows holding the board's message
// as lines the builder already wrapped, two request links above it and the Back/Next footer. The original
// builder keeps every text, link and command; this pass moves the panel, the links and the footer, and
// carries each line with the panel's left edge (its right bound follows the panel's right edge).
void layout_board_confidence(State& s, std::uint32_t display, GuiCanvas canvas) {
    using namespace paged_screen;
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "board confidence";
    constexpr ScreenRect panel_box{110, 155, 780, 540};
    const ScreenLayout shell{canvas};
    int message = -1, footer = -1;
    if (const auto decline = bind_table(screen, shell, panel_box, [&](std::uint32_t grid) { return screen.columns(grid) == 1; }, message, footer))
        return ui::note_decline(name, decline);
    const unsigned controls = ui::control_count(screen);
    const auto message_grid = screen.grid(message);
    const unsigned rows = screen.rows(message_grid);
    if (!rows || rows > 30) return ui::note_decline(name, {"rows", "message"});
    if (c.u8(message_grid + 0xbef)) return ui::note_decline(name, {"scrollbar", "message"});
    const auto t = table_for(canvas, panel_box, rows);
    if (const auto reason = ui::problem(t, canvas); !reason.empty()) return ui::note_decline(name, {reason, "table"});
    const auto& panel = t.panel;
    const int lead = panel.left - panel_box.left, trail = panel.right - panel_box.right;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != message) continue;
        const int left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        if (!left || !right) continue;
        // A full line spans the panel's text area; anything shorter is a fragment that keeps its width.
        c.put32(at + 0x28, left + lead);
        c.put32(at + 0x2c, right >= panel_box.right - 10 ? right + trail : right + lead);
    }
    move_chrome(screen, c, controls, shell, panel_box, panel);
    commit.grid(message_grid, panel);
    commit.button_row(unsigned(footer), t.row, controls);
}
}

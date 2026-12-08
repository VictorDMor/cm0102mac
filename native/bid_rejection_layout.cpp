#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
// Rejecting an offer (builder 0x1041f8f0, opened from the offer decision's Reject and from the proposal
// screen when its offer is refused): a panel at 110,140-780,545 with a two-column grid, two lines of text over
// the full width (the question and the chosen reason), the reasons themselves as choices in the wide column
// (a radio-style label or a button each), and a footer of two buttons (No/Yes) or three when several offers
// are pending (No/All/Yes). The original builder keeps every text, choice and command; this pass makes a kit
// dialog (ui_kit.hpp) of it: the panel centered under the title bars and at most 800 wide, trailing empty rows
// dropped so it is only as tall as its choices, the choices' cells following the new width (the wide column takes
// it), full lines following both edges, and the kit's footer row right-aligned under the panel.
void layout_bid_rejection(State& s, std::uint32_t display, GuiCanvas canvas) {
    using namespace paged_screen;
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "bid rejection";
    constexpr ScreenRect panel_box{110, 140, 780, 545}, footer_classic{100, 555, 790, 590};
    int panel = -1, footer = -1;
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        int* slot = box == panel_box && screen.columns(grid) == 2 ? &panel
                  : box == footer_classic && screen.rows(grid) == 1 && screen.columns(grid) >= 2 && screen.columns(grid) <= 3 ? &footer : nullptr;
        if (!slot) continue;
        if (*slot >= 0) return ui::note_decline(name, {"ambiguous", slot == &panel ? "panel" : "footer"});
        *slot = int(i);
    }
    if (panel < 0) return ui::note_decline(name, {"missing", "panel"});
    if (footer < 0) return ui::note_decline(name, {"missing", "footer"});
    const ScreenLayout shell{canvas}, classic{GuiCanvas{}};
    const ScreenRect kept[]{shell.title(), shell.subtitle(), classic.title(), classic.subtitle()};
    if (const auto decline = ui::bind_standalone(screen, kept)) return ui::note_decline(name, decline);
    const auto panel_grid = screen.grid(panel), footer_grid = screen.grid(footer);
    const unsigned rows = screen.rows(panel_grid), buttons = screen.columns(footer_grid);
    // A scrollbar narrows the columns and is not ours to move; keep that state as built.
    if (!rows || rows > 30) return ui::note_decline(name, {"rows", "panel"});
    if (c.u8(panel_grid + 0xbef)) return ui::note_decline(name, {"scrollbar", "panel"});
    unsigned last = 0;
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != panel) continue;
        const unsigned row = c.u32(at + 0x24);
        if (row >= rows) return ui::note_decline(name, {"row out of range", "panel"});
        last = std::max(last, row);
    }
    // The rows after the last choice stay out of the panel, with one empty row of padding.
    const unsigned count = std::min(rows, last + 2);
    const int panel_height = int(count) * ui::token::row_game + 16;
    const auto d = ui::dialog(canvas, {shell.content(panel_box.top).top, panel_height, ui::token::dialog_cap, {buttons, 0, 0}});
    if (const auto reason = ui::problem(d, canvas); !reason.empty()) return ui::note_decline(name, {reason, "dialog"});
    const auto& body = d.panel;
    const int lead = body.left - panel_box.left, trail = body.right - panel_box.right;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    // Read the columns the builder's rectangle produced, not the ones a previous pass left behind.
    screen.measure(panel_grid);
    ColumnMap map;
    if (!map.read(c, screen, panel_grid, panel_box.width(), body)) return ui::note_decline(name, {"columns", "panel"});
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != panel) continue;
        const int left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        if (left && right) {
            // A full line follows the panel's right edge; a link measured to its words keeps its width.
            c.put32(at + 0x28, left + lead);
            c.put32(at + 0x2c, right >= panel_box.right - 10 ? right + trail : right + lead);
        } else if (c.u32(at + 0x20) < map.count()) {
            const auto [first, last_x] = map.cell(c.u32(at + 0x20));
            c.put32(at + 0x28, first); c.put32(at + 0x2c, last_x);
        }
    }
    // Rows beyond the compacted table do not exist any more; the used-row range and scroll position stay.
    commit.rows(panel_grid, body, count, std::nullopt);
    commit.button_row(unsigned(footer), d.row, controls);
}
}

#include "form_layout.hpp"
#include "ui_kit_screen.hpp"
#include <algorithm>
#include <array>

namespace cm::aot {
// Search filters (SEARCH_SCREENS::BuildFilter, 0x10329fd0) on the kit's form. The builder always emits the backdrop, the panel
// (107,50 or 125 to 781, symmetric), the tab toolbar, the Cancel/OK footer and seven overlay field grids on one rectangle
// (general, nationality, base, value, two attribute groups, text); popup grids follow them and are placed by their picker.
// The title and the Clear button are standalone. The pitch the original draws behind the fields belongs to the footer grid,
// each line with explicit bounds; the fields' text and range controls can carry explicit bounds too. Anything else declines.
void layout_search_filters(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    ui::Stopwatch stopwatch;
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("search filters", {reason, slot}); };
    if (ui::grid_count(screen) < 11) return decline("missing", "fields");
    const auto panel = screen.rect(screen.grid(1)), fields = screen.rect(screen.grid(4));
    if (panel.left != 107 || panel.right != 781 || (panel.top != 50 && panel.top != 125) || panel.bottom != 599 - panel.top)
        return decline("missing", "panel");
    if (screen.rect(screen.grid(0)) != ScreenRect{0, 0, 799, 599}) return decline("missing", "backdrop");
    if (fields != ScreenRect{132, panel.top + 105, 756, panel.bottom - 65}) return decline("missing", "fields");
    if (screen.rect(screen.grid(2)) != ScreenRect{117, panel.top + 65, 367, panel.top + 85}) return decline("missing", "tabs");
    const auto footer_grid = screen.grid(3);
    if (screen.rect(footer_grid) != ScreenRect{117, panel.bottom - 40, 771, panel.bottom - 10} || screen.rows(footer_grid) != 1 ||
        screen.columns(footer_grid) != 2) return decline("missing", "footer");
    unsigned rows = 0;
    for (unsigned i = 4; i < 11; ++i) {
        if (screen.rect(screen.grid(i)) != fields) return decline("missing", "fields");
        rows = std::max(rows, unsigned(screen.rows(screen.grid(i))));
    }
    const ScreenRect title{117, panel.top + 10, 771, panel.top + 55}, clear{646, panel.top + 65, 771, panel.top + 85};
    const std::array<ScreenRect, 2> kept{title, clear};
    if (const auto d = ui::bind_standalone(screen, kept)) return ui::note_decline("search filters", d);

    // A finite form gains breathing room, with a cap on row height and width so an ultrawide window does not spread a
    // handful of fields across the desk.
    const ScreenRect pitch{fields.left - 5, fields.top - 5, fields.right + 5, fields.bottom + 5};
    const auto f = ui::form({.area = {ui::token::content_left, 50, canvas.width - ui::token::content_right, canvas.height - 50},
                             .cap = ui::token::form_wide_cap,
                             .height = std::min(panel.height() + canvas.height - 600, int(rows) * 32 + 170),
                             .footer = {2, 0, 0}});
    if (const auto reason = ui::problem(f, canvas); !reason.empty()) return decline(reason, "form");

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    const unsigned controls = ui::control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72);
        const auto before = screen.rect(at + 0x10);
        if (owner < 0 && before == title) commit.move(at, f.title);
        else if (owner < 0 && before == clear) commit.move(at, f.toolbar_trailing);
        else if (owner == 3 && ui::decoration(screen, at)) commit.bounds(at, ui::map(ui::text_bounds(screen, at), pitch, f.body));
        else if (owner >= 4 && owner <= 10) commit.bounds(at, ui::map(ui::text_bounds(screen, at), fields, f.fields));
    }
    commit.grid(screen.grid(0), {0, 0, canvas.width - 1, canvas.height - 1});
    commit.grid(screen.grid(1), f.panel);
    commit.grid(screen.grid(2), f.toolbar_leading);
    commit.button_row(3, f.row, controls);
    for (unsigned i = 4; i < 11; ++i) commit.grid(screen.grid(i), f.fields);
}
}

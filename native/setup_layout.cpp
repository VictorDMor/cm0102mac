#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
// New Game setup screens (SETUP.CPP), each opened from the start screen's choices by the history node's builder:
//   0x103373a0 Select Start Season and 0x10337890 Network Play: the shared choice list (0x1074a650), a grid of two or three
//     columns of buttons at 110,145-780,535 and the Back/Next footer.
//   0x10339b80 Enter Name: first name, second name, password and its retyping, four one-row grids of three cells
//     (label, colon, field) at 150,y-740,y+60 and a Cancel/Next footer at 100,555-790,590.
//   0x1033a780 Select Nationality (a four-column list under a Filter menu) and 0x1033b370 Select Team (a six-column list
//     under an optional Nation menu): one table at 110,145 or 170-780,535 and the footer.
// The builders keep every text, style, control, command and history value; these passes only move rectangles, as the
// startup and league-selection passes do. Each declines (classic geometry) any shape it does not know.
namespace {
using namespace paged_screen;
// The one grid `accepts` takes and the one Back/Next (Cancel/Next) footer, read-only; `body` gets the grid's index.
template <class Accepts>
ui::Decline bind_setup(const GuestScreen& screen, const ScreenLayout& shell, std::string_view slot, Accepts accepts, int& body, int& footer) {
    body = footer = -1;
    const unsigned grids = ui::grid_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        int* found = accepts(grid) ? &body : is_footer(screen, grid, shell) ? &footer : nullptr;
        if (!found) continue;
        if (*found >= 0) return {"ambiguous", found == &body ? slot : "footer"};
        *found = int(i);
    }
    if (body < 0) return {"missing", slot};
    if (footer < 0) return {"missing", "footer"};
    return {};
}
// The kit's two-button row in the canvas's bottom band, right-aligned to `panel`.
ui::ButtonRow bottom_row(GuiCanvas canvas, ScreenRect panel) {
    return ui::buttons({panel.left, canvas.height - ui::token::inset - ui::token::button_height, panel.right, canvas.height - ui::token::inset},
                       {2, 0, 0});
}
}

void layout_setup_choices(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    ui::Stopwatch stopwatch;
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("setup choices", {reason, slot}); };
    int found_body = -1, found_footer = -1;
    if (const auto d = bind_setup(screen, shell, "choices", [&](std::uint32_t grid) {
            const auto columns = screen.columns(grid), rows = screen.rows(grid);
            return screen.rect(grid) == ScreenRect{110, 145, 780, 535} && (columns == 2 || columns == 3) && (rows == 6 || rows == 7);
        }, found_body, found_footer)) return ui::note_decline("setup choices", d);
    const auto body = screen.grid(unsigned(found_body));
    const unsigned columns = screen.columns(body), rows = screen.rows(body);
    const unsigned controls = ui::control_count(screen);
    // Where each button sits is its own cell; a list that scrolls (more cells than rows) stays as built.
    unsigned used = 0, buttons = 0;
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != found_body) continue;
        const int column = c.i32(at + 0x20), row = c.i32(at + 0x24);
        if (column < 0 || unsigned(column) >= columns || row < 0 || unsigned(row) >= rows) return decline("scrolls", "choices");
        used = std::max(used, unsigned(row) + 1); ++buttons;
    }
    if (!buttons) return decline("empty", "choices");

    constexpr int gap = 8, minimum_row = 44, maximum_row = 66;
    auto available = shell.content();
    available.bottom -= ui::token::section;
    const int width = std::min(1120, available.width());
    available.left += (available.width() - width) / 2;
    available.right = available.left + width;
    const int lowest = int(used) * minimum_row + int(used - 1) * gap;
    if (lowest > available.height()) return decline("does not fit", "choices");
    const int height = std::min(available.height(), int(used) * maximum_row + int(used - 1) * gap);
    ScreenRect panel{available.left, available.top, available.right, available.top + height};
    const int shift = (available.height() - height) / 2;
    panel.top += shift; panel.bottom += shift;
    std::vector<FormTrack> down, across;
    for (unsigned row = 0; row < used; ++row) {
        if (row) down.push_back({gap});
        down.push_back({minimum_row, 1, maximum_row});
    }
    for (unsigned column = 0; column < columns; ++column) {
        if (column) across.push_back({10});
        across.push_back({0, 1});
    }
    const auto row_boxes = form_tracks(panel, down, false), column_boxes = form_tracks(panel, across, true);
    const auto row = bottom_row(canvas, panel);
    if (const auto reason = ui::problem(row); !reason.empty()) return decline(reason, "footer");

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    screen.set_rows(body, used);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != found_body) continue;
        const auto column = column_boxes[unsigned(c.i32(at + 0x20)) * 2], cell_row = row_boxes[unsigned(c.i32(at + 0x24)) * 2];
        c.put32(at + 0x28, column.left); c.put32(at + 0x2c, column.right);
        c.put32(at + 0x30, cell_row.top); c.put32(at + 0x34, cell_row.bottom);
    }
    commit.grid(body, panel);
    commit.button_row(unsigned(found_footer), row, controls);
}

// Enter Name: the same block as the other entry dialogs, on the kit's dialog: the four field rows in a panel centered under
// the title bars and at most 800 wide, in the upper middle of the content area, and the Cancel/Next row under it.
void layout_setup_name(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    ui::Stopwatch stopwatch;
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("setup name", {reason, slot}); };
    const unsigned grids = ui::grid_count(screen);
    int fields[4]{-1, -1, -1, -1}, footer = -1;
    unsigned seen = 0;
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if (box.left == 150 && box.right == 740 && box.height() == 60 && screen.columns(grid) == 3 && screen.rows(grid) == 1) {
            const int slot = (box.top - 217) / 62;
            if (slot < 0 || slot > 3 || box.top != 217 + slot * 62) return decline("unknown grid", "fields");
            if (fields[slot] >= 0) return decline("ambiguous", "fields");
            fields[slot] = int(i); ++seen;
        } else if (is_footer(screen, grid, shell)) {
            if (footer >= 0) return decline("ambiguous", "footer");
            footer = int(i);
        }
    }
    if (seen != 4) return decline("missing", "fields");
    if (footer < 0) return decline("missing", "footer");

    constexpr int row_height = 52;
    const auto content = shell.content();
    const int rows_height = 4 * row_height + 3 * ui::token::section;
    const int block = rows_height + ui::token::section + ui::token::button_height;
    if (block > content.height()) return decline("does not fit", "fields");
    const int top = content.top + std::max(0, (content.height() - block) / 3);
    const auto d = ui::dialog(canvas, {top, rows_height, ui::token::dialog_cap, {2, 0, 0}});
    if (const auto reason = ui::problem(d, canvas); !reason.empty()) return decline(reason, "dialog");
    const std::array<FormTrack, 7> tracks{{{row_height}, {ui::token::section}, {row_height}, {ui::token::section}, {row_height},
                                           {ui::token::section}, {row_height}}};
    const auto boxes = form_tracks(d.panel, tracks, false);

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    for (unsigned row = 0; row < 4; ++row) commit.grid(screen.grid(unsigned(fields[row])), boxes[row * 2]);
    commit.button_row(unsigned(footer), d.row, ui::control_count(screen));
}

// Select Nationality (four columns) and Select Team (six columns): one list of names under a small menu, with as many
// rows as the canvas holds up to thirty, and the kit's Back/Next row.
void layout_setup_list(State& s, std::uint32_t display, GuiCanvas canvas, unsigned expected_columns) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    ui::Stopwatch stopwatch;
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("setup list", {reason, slot}); };
    int table = -1, footer = -1;
    if (const auto d = bind_setup(screen, shell, "table", [&](std::uint32_t grid) {
            const auto box = screen.rect(grid);
            return (box == ScreenRect{110, 145, 780, 535} || box == ScreenRect{110, 170, 780, 535}) && screen.columns(grid) == expected_columns;
        }, table, footer)) return ui::note_decline("setup list", d);
    const auto body = screen.grid(unsigned(table));
    const int top = screen.rect(body).top;
    const auto original_rows = screen.rows(body);
    if (!original_rows || original_rows > 30) return decline("rows", "table");
    // The builders pick the rows' font 3 (0x1076d470).
    const int line_height = c.i32(c.toc(-0x740c)) != -1 ? 21 : c.i32(c.toc(-0x3bdc) + 3 * 0x1404);
    if (line_height <= 0) return decline("font", "table");
    auto available = shell.content(top);
    const int width = std::min(expected_columns == 4 ? 1120 : 1400, available.width());
    available.left += (available.width() - width) / 2; available.right = available.left + width;
    available.bottom = shell.footer().bottom;
    const int original_height = screen.rect(body).height();
    const std::array<FormTrack, 3> tracks{{{original_height, 1, std::max(original_height, 30 * line_height + 16)}, {10}, {35}}};
    const auto boxes = form_tracks(available, tracks, false);
    const auto list = boxes[0];
    const int rows = std::clamp((list.height() - 16) / line_height, int(original_rows), 30);
    const int menu_width = std::clamp(width / 6, 125, 165);
    const auto row = bottom_row(canvas, list);
    if (const auto reason = ui::problem(row); !reason.empty()) return decline(reason, "footer");

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    screen.show_rows(body, original_rows, rows);
    screen.set_rows(body, rows);
    screen.hide_scrollbar_if_fits(body, rows);
    screen.resize_rows(body);
    // The menus above the table keep their side of it: Nation at the left edge, Filter at the right.
    const unsigned controls = ui::control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0) continue;
        const auto old = screen.rect(at + 0x10);
        if (old == ScreenRect{110, 145, 235, 165}) commit.move(at, {list.left, old.top, list.left + menu_width, old.bottom});
        else if (old == ScreenRect{655, 145, 780, 165}) commit.move(at, {list.right - menu_width, old.top, list.right, old.bottom});
    }
    commit.grid(body, list);
    commit.button_row(unsigned(footer), row, controls);
}

// Game Settings (0x1033d030, opened by 0x1033ce70 or 0x1033cf20 as a modal over the menu or the start screen): a dimming
// grid over the whole canvas, a 600x500 panel (475 when one language is installed) with a title, the version and the
// Defaults button, one options grid of five columns by 16 to 19 rows (the original fourteen rows and the host rows
// added after them) with its pitch stripes behind (on the footer grid, with explicit bounds), the option lists' popup
// grids on the options' rectangle, and the Cancel/OK footer. The builder draws everything at the classic rectangles; this
// pass runs at its end, before the host rows' cells are published, and puts it on the kit's form: centered right of the
// career menu, at most 760 wide, rows up to 28px. The language, currency, font and auto-save lists open from their cells
// as before. The modal is built into the page underneath, so the page's own controls are not the skeleton's business.
void layout_game_settings(State& s, GuiCanvas canvas) {
    if (canvas.original()) return;
    guest::Cpu c(s);
    const auto root = c.toc(-0x7bb0);
    const auto display = c.u32(root + 0x24 + c.i16(root + 0x2c58) * 0x2c0);
    const GuestScreen screen{c, display};
    ui::Stopwatch stopwatch;
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("game settings", {reason, slot}); };
    const unsigned grids = ui::grid_count(screen);
    if (grids < 4) return decline("missing", "panel");
    const bool dimmed = screen.rect(screen.grid(0)) == ScreenRect{0, 0, 799, 599};
    const unsigned first = dimmed ? 1 : 0;
    if (grids < first + 3) return decline("missing", "options");
    const auto panel_grid = screen.grid(first), footer_grid = screen.grid(first + 1), options_grid = screen.grid(first + 2);
    const auto classic = screen.rect(panel_grid);
    const int height = classic.bottom - classic.top + 1;
    if (classic.left != 145 || classic.right != 744 || (height != 500 && height != 475) ||
        classic.top != (height == 500 ? 50 : 63)) return decline("missing", "panel");
    const ScreenRect fields{170, classic.top + 100, 719, classic.bottom - 65};
    const ScreenRect pitch{165, classic.top + 95, 724, classic.bottom - 60};
    if (screen.rect(footer_grid) != ScreenRect{155, classic.bottom - 40, 734, classic.bottom - 10} || screen.rows(footer_grid) != 1 ||
        screen.columns(footer_grid) != 2) return decline("missing", "footer");
    if (screen.rect(options_grid) != fields || screen.columns(options_grid) != 5) return decline("missing", "options");
    const unsigned rows = screen.rows(options_grid);
    if (!rows || rows > 30) return decline("rows", "options");

    const auto f = ui::form({.area = {ui::token::content_left, 30, canvas.width - ui::token::content_right, canvas.height - 30},
                             .cap = 760, .height = int(rows) * 28 + 165, .toolbar_leading = 390, .footer = {2, 0, 0}});
    if (const auto reason = ui::problem(f, canvas); !reason.empty()) return decline(reason, "form");
    const ScreenRect title{155, classic.top + 10, 734, classic.top + 55};
    const ScreenRect version{165, classic.top + 65, 555, classic.top + 85};
    const ScreenRect defaults{609, classic.top + 65, 734, classic.top + 85};

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    const unsigned controls = ui::control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = screen.control(i);
        const int owner = c.i16(control + 0x72);
        const auto before = screen.rect(control + 0x10);
        if (owner < 0) {
            if (before == title) commit.move(control, f.title);
            else if (before == version) commit.move(control, f.toolbar_leading);
            else if (before == defaults) commit.move(control, f.toolbar_trailing);
        } else if (owner == int(first + 1) && ui::decoration(screen, control) &&
                   before.left >= pitch.left && before.right <= pitch.right && before.top >= pitch.top && before.bottom <= pitch.bottom) {
            commit.move(control, ui::map(before, pitch, f.body));
        }
    }
    if (dimmed) commit.grid(screen.grid(0), {0, 0, canvas.width - 1, canvas.height - 1});
    commit.grid(panel_grid, f.panel);
    commit.button_row(first + 1, f.row, controls);
    // The option lists' popups have no bounds of their own until they open; the grids on the options' rectangle follow it.
    for (unsigned i = first + 2; i < grids; ++i)
        if (screen.rect(screen.grid(i)) == fields) commit.grid(screen.grid(i), f.fields);
}
}

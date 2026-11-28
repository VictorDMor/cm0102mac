#include "paged_screen_layout.hpp"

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
struct Found { int body = -1, footer = -1; bool ambiguous = false; };
}

void layout_setup_choices(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    Found found;
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto columns = screen.columns(grid), rows = screen.rows(grid);
        if (screen.rect(grid) == ScreenRect{110, 145, 780, 535} && (columns == 2 || columns == 3) && (rows == 6 || rows == 7)) {
            found.ambiguous |= found.body >= 0; found.body = int(i);
        } else if (is_footer(screen, grid, shell)) { found.ambiguous |= found.footer >= 0; found.footer = int(i); }
    }
    if (found.ambiguous || found.body < 0 || found.footer < 0) return;
    const auto body = screen.grid(found.body);
    const unsigned columns = screen.columns(body), rows = screen.rows(body);
    // Where each button sits is its own cell; a list that scrolls (more cells than rows) stays as built.
    unsigned used = 0, buttons = 0;
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != found.body) continue;
        const int column = c.i32(at + 0x20), row = c.i32(at + 0x24);
        if (column < 0 || unsigned(column) >= columns || row < 0 || unsigned(row) >= rows) return;
        used = std::max(used, unsigned(row) + 1); ++buttons;
    }
    if (!buttons) return;

    constexpr int gap = 8, minimum_row = 44, maximum_row = 66;
    auto available = shell.content();
    available.bottom -= 10;
    const int width = std::min(1120, available.width());
    available.left += (available.width() - width) / 2;
    available.right = available.left + width;
    const int lowest = int(used) * minimum_row + int(used - 1) * gap;
    if (lowest > available.height()) return;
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

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    screen.write(body, panel);
    screen.set_rows(body, used);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != found.body) continue;
        const auto column = column_boxes[unsigned(c.i32(at + 0x20)) * 2], row = row_boxes[unsigned(c.i32(at + 0x24)) * 2];
        c.put32(at + 0x28, column.left); c.put32(at + 0x2c, column.right);
        c.put32(at + 0x30, row.top); c.put32(at + 0x34, row.bottom);
    }
    screen.measure(body);
    screen.publish(body);
    place_footer(screen, c, screen.grid(found.footer),
                 {panel.right - 340, canvas.height - 45, panel.right, canvas.height - 10});
}

void layout_setup_name(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    int fields[4]{-1, -1, -1, -1}, footer = -1;
    unsigned seen = 0;
    bool ambiguous = false;
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if (box.left == 150 && box.right == 740 && box.height() == 60 && screen.columns(grid) == 3 && screen.rows(grid) == 1) {
            const int slot = (box.top - 217) / 62;
            if (slot < 0 || slot > 3 || box.top != 217 + slot * 62 || fields[slot] >= 0) return;
            fields[slot] = int(i); ++seen;
        } else if (is_footer(screen, grid, shell)) { ambiguous |= footer >= 0; footer = int(i); }
    }
    if (ambiguous || seen != 4 || footer < 0) return;

    // The same block as the other entry dialogs: centred under the title bars and at most 800 wide, in the upper middle
    // of the content area, then the equal footer buttons right-aligned under it.
    constexpr int row_height = 52, gap = 10, button_height = 35;
    auto available = shell.content();
    const int width = std::min(800, available.width());
    available.left += (available.width() - width) / 2; available.right = available.left + width;
    const int block = 4 * row_height + 3 * gap + gap + button_height;
    if (block > available.height()) return;
    const int top = available.top + std::max(0, (available.height() - block) / 3);
    const std::array<FormTrack, 9> tracks{{{row_height}, {gap}, {row_height}, {gap}, {row_height}, {gap}, {row_height}, {gap}, {button_height}}};
    const auto boxes = form_tracks({available.left, top, available.right, top + block}, tracks, false);

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    for (unsigned row = 0; row < 4; ++row) {
        const auto grid = screen.grid(unsigned(fields[row]));
        screen.write(grid, boxes[row * 2]);
        screen.measure(grid);
        screen.publish(grid);
    }
    const int total = std::min(available.width(), 2 * 190);
    place_footer(screen, c, screen.grid(unsigned(footer)),
                 {available.right - total, boxes[8].top, available.right, boxes[8].bottom});
}

// Select Nationality (four columns) and Select Team (six columns): one list of names under a small menu, with as many
// rows as the canvas holds up to thirty, and the compact footer.
void layout_setup_list(State& s, std::uint32_t display, GuiCanvas canvas, unsigned expected_columns) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    int table = -1, footer = -1, top = 0;
    bool ambiguous = false;
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if ((box == ScreenRect{110, 145, 780, 535} || box == ScreenRect{110, 170, 780, 535}) &&
            screen.columns(grid) == expected_columns) {
            ambiguous |= table >= 0; table = int(i); top = box.top;
        } else if (is_footer(screen, grid, shell)) { ambiguous |= footer >= 0; footer = int(i); }
    }
    const auto original_rows = table >= 0 ? screen.rows(screen.grid(unsigned(table))) : 0u;
    if (ambiguous || table < 0 || footer < 0 || !original_rows || original_rows > 30) return;
    // The builders pick the rows' font 3 (0x1076d470).
    const int line_height = c.i32(c.toc(-0x740c)) != -1 ? 21 : c.i32(c.toc(-0x3bdc) + 3 * 0x1404);
    if (line_height <= 0) return;
    auto available = shell.content(top);
    const int width = std::min(expected_columns == 4 ? 1120 : 1400, available.width());
    available.left += (available.width() - width) / 2; available.right = available.left + width;
    available.bottom = shell.footer().bottom;
    const auto body = screen.grid(unsigned(table));
    const int original_height = screen.rect(body).height();
    const std::array<FormTrack, 3> tracks{{{original_height, 1, std::max(original_height, 30 * line_height + 16)}, {10}, {35}}};
    const auto boxes = form_tracks(available, tracks, false);
    const auto list = boxes[0];
    const int rows = std::clamp((list.height() - 16) / line_height, int(original_rows), 30);
    const int menu_width = std::clamp(width / 6, 125, 165);

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    screen.write(body, list);
    screen.show_rows(body, original_rows, rows);
    screen.set_rows(body, rows);
    screen.hide_scrollbar_if_fits(body, rows);
    screen.resize_rows(body);
    // The menus above the table keep their side of it: Nation at the left edge, Filter at the right.
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0) continue;
        const auto old = screen.rect(at + 0x10);
        ScreenRect box = old;
        if (old == ScreenRect{110, 145, 235, 165}) box = {list.left, old.top, list.left + menu_width, old.bottom};
        else if (old == ScreenRect{655, 145, 780, 165}) box = {list.right - menu_width, old.top, list.right, old.bottom};
        else continue;
        screen.write(at + 0x10, box);
        c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
        c.put32(at + 0x30, box.top); c.put32(at + 0x34, box.bottom);
    }
    screen.measure(body);
    screen.publish(body);
    place_footer(screen, c, screen.grid(unsigned(footer)),
                 {list.right - 340, canvas.height - 45, list.right, canvas.height - 10});
}

// Game Settings (0x1033d030, opened by 0x1033ce70 or 0x1033cf20 as a modal over the menu or the start screen): a dimming
// grid over the whole canvas, a 600x500 panel (475 when one language is installed) with a title, the version and the
// Defaults button, one options grid of five columns by 16 to 19 rows (the original fourteen rows and the host rows
// added after them) with its pitch stripes behind, and the Cancel/OK footer. The builder draws everything at the
// classic rectangles; this pass runs at its end, before the host rows' cells are published. It moves the panel to the
// middle of the area right of the career menu, widens it and gives the rows up to 28px, laying the title, the
// Defaults row, the body and the footer out in the same vertical tracks the classic panel has (10, 45, 10, 20, 10,
// body, 20, 30, 10 at 500px). The language, currency, font and auto-save lists open from their cells as before.
void layout_game_settings(State& s, GuiCanvas canvas) {
    if (canvas.original()) return;
    guest::Cpu c(s);
    const auto root = c.toc(-0x7bb0);
    const auto display = c.u32(root + 0x24 + c.i16(root + 0x2c58) * 0x2c0);
    const GuestScreen screen{c, display};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    if (grids < 4) return;
    const bool dimmed = screen.rect(screen.grid(0)) == ScreenRect{0, 0, 799, 599};
    const unsigned first = dimmed ? 1 : 0;
    if (grids < first + 3) return;
    const auto panel_grid = screen.grid(first), footer_grid = screen.grid(first + 1), options_grid = screen.grid(first + 2);
    const auto classic = screen.rect(panel_grid);
    const int height = classic.bottom - classic.top + 1;
    if (classic.left != 145 || classic.right != 744 || (height != 500 && height != 475) ||
        classic.top != (height == 500 ? 50 : 63)) return;
    const ScreenRect fields{170, classic.top + 100, 719, classic.bottom - 65};
    const ScreenRect pitch{165, classic.top + 95, 724, classic.bottom - 60};
    if (screen.rect(footer_grid) != ScreenRect{155, classic.bottom - 40, 734, classic.bottom - 10} ||
        screen.rect(options_grid) != fields || screen.columns(options_grid) != 5) return;
    const unsigned rows = screen.rows(options_grid);
    if (!rows || rows > 30) return;

    // The area right of the career menu, as Debugging Options uses.
    const ScreenRect area{110, 30, canvas.width - 20, canvas.height - 30};
    FormMetrics metrics;
    metrics.maximum_width = 760;
    metrics.maximum_height = int(rows) * 28 + 165;
    const auto panel = form_layout(area, metrics).panel;
    const std::array<FormTrack, 9> down{{{10}, {45}, {10}, {20}, {10}, {0, 1}, {20}, {30}, {10}}};
    const auto bands = form_tracks(panel, down, false);
    const ScreenRect title{panel.left + 10, bands[1].top, panel.right - 10, bands[1].bottom};
    const ScreenRect version{panel.left + 20, bands[3].top, panel.left + 410, bands[3].bottom};
    const ScreenRect defaults{panel.right - 135, bands[3].top, panel.right - 10, bands[3].bottom};
    const ScreenRect body{panel.left + 20, bands[5].top, panel.right - 20, bands[5].bottom};
    const ScreenRect list{body.left + 5, body.top + 5, body.right - 5, body.bottom - 5};
    const ScreenRect footer{panel.right - 310, bands[7].top, panel.right - 10, bands[7].bottom};
    const auto transform = [&](ScreenRect rect) {
        const auto x = [&](int value) { return body.left + (value - pitch.left) * body.width() / pitch.width(); };
        const auto y = [&](int value) { return body.top + (value - pitch.top) * body.height() / pitch.height(); };
        return ScreenRect{x(rect.left), y(rect.top), x(rect.right), y(rect.bottom)};
    };

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = screen.control(i);
        const int owner = c.i16(control + 0x72);
        const auto before = screen.rect(control + 0x10);
        ScreenRect after = before;
        if (owner < 0) {
            if (before == ScreenRect{155, classic.top + 10, 734, classic.top + 55}) after = title;
            else if (before == ScreenRect{165, classic.top + 65, 555, classic.top + 85}) after = version;
            else if (before == ScreenRect{609, classic.top + 65, 734, classic.top + 85}) after = defaults;
            else continue;
            screen.write(control + 0x10, after);
            c.put32(control + 0x28, after.left); c.put32(control + 0x2c, after.right);
            c.put32(control + 0x30, after.top); c.put32(control + 0x34, after.bottom);
        } else if (owner == int(first + 1) && !c.u32(control + 8) && !c.u8(control + 0x78) &&
                   before.left >= pitch.left && before.right <= pitch.right && before.top >= pitch.top && before.bottom <= pitch.bottom) {
            // The pitch stripes and lines the original draws behind the options carry explicit bounds.
            after = transform(before);
            screen.write(control + 0x10, after);
            c.put32(control + 0x28, after.left); c.put32(control + 0x2c, after.right);
            c.put32(control + 0x30, after.top); c.put32(control + 0x34, after.bottom);
        }
    }
    std::vector<unsigned> moved{first, first + 1};
    if (dimmed) { screen.write(screen.grid(0), {0, 0, canvas.width - 1, canvas.height - 1}); moved.push_back(0); }
    screen.write(panel_grid, panel);
    screen.write(footer_grid, footer);
    c.put8(footer_grid + 0xbb2, 1); c.put8(footer_grid + 0xbb3, 1);
    for (unsigned i = first + 2; i < grids; ++i)
        if (screen.rect(screen.grid(i)) == fields) { screen.write(screen.grid(i), list); moved.push_back(i); }
    // The language, currency, font and auto-save lists have no bounds of their own until they open.
    for (const auto i : moved) {
        screen.measure(screen.grid(i));
        screen.publish(screen.grid(i));
    }
}
}

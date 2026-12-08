#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"
#include <algorithm>
#include <array>
#include <vector>

namespace cm::aot {
// Message screens (the offer decision from the news, transfer completion, transfer-list confirmation, an
// offer's restriction and feedback messages, the staff release, the manager's job confirmations: apply for
// a job, rescind the contract, retire, and the questions and notices opened from the news or a person: scouting,
// choosing two players, the Intertoto place, a job offer, a transfer request, an invalid national squad, and FILE_SCREENS' generic
// message box with the confirmation before a match, whose message is a grid row per wrapped line): the title and subtitle, one wrapped or centered message in a
// one-column grid at 110,140-780,545 (110,145-780,535 for the manager's confirmations), and a row of
// buttons that is either a grid of one to six columns or one standalone control at 100,555-790,590 (110,555-780,590 for the national team notices). Their builders place the message by
// row (a short message in the middle row of nineteen) and size the buttons by a column specification, so
// the original shape is a tall panel with a few words in it and unequal buttons.
//
// The trial period selection (one row of a label, a minus button, the weeks and a plus button) has the same
// panel as a grid of seven columns and no explicit text bounds: its cells follow the new width with only the
// label column growing, like a table's.
//
// Here the screen becomes a kit dialog (ui_kit.hpp): a centered panel, at most 800 wide, only as tall as its message needs plus a
// row of padding on each side, in the upper third of the content area, with the kit's footer row of equal buttons right-aligned
// under it. Only positions change: the grid's rectangle and row count, the rows of its controls (kept in order and spacing),
// their text bounds and the button cells.
//
// The report requests of the person menu (Medical Report 0x106b6f70, the fitness coach's report 0x106bc020 and Create Note 0x10701690)
// stack two or three grids of different column counts over the same rectangle (the message in the seven-column one, the
// choices or fields in a three- and a two-column one, each in its own rows of the shared row space) and may have a
// button above the panel's right edge ("Select all"). With `layered` the extra grids that share the message's rectangle
// are moved as one panel: the same rows, the same compaction, their columns carried like the message's.
//
// Previous offers (builder 0x10422600) is a message screen with a one-row subtitle grid at 100,80-790,125 (a centered text and
// its link) and one standalone footer button: the subtitle grid follows the shell's subtitle, its texts carried to the new
// centre together.
namespace {
// The classic button strip, and the narrower one of the national team notices (its one Ok button is panel-wide).
constexpr ScreenRect footer_box{100, 555, 790, 590}, notice_box{110, 555, 780, 590};
constexpr std::array<ScreenRect, 3> message_boxes{{{110, 140, 780, 545}, {110, 145, 780, 535}, {110, 155, 780, 545}}};

// What binding found: the grids by index, the message's used rows, and the standalone controls the pass moves.
struct Bound {
    int message = -1, footer = -1, standalone = -1, subtitle = -1;
    ScreenRect message_box = message_boxes[0];
    unsigned rows = 0, first = 0, last = 0, buttons = 0;
    std::vector<unsigned> layers, layer_first, layer_last, headers;
    int layer_index(int owner) const {
        for (unsigned k = 0; k < layers.size(); ++k) if (int(layers[k]) == owner) return int(k);
        return -1;
    }
};

// Read-only: the message grid (one of the classic boxes, one or seven columns), the layers over it, the footer (a one-row grid
// of one to six columns or one standalone control), and every other control accounted for.
ui::Decline bind(guest::Cpu& c, const GuestScreen& screen, GuiCanvas canvas, bool layered, Bound& b) {
    const unsigned boxes = layered ? 3 : 2;
    const auto is_message_box = [&](ScreenRect box) { return std::find(message_boxes.begin(), message_boxes.begin() + boxes, box) != message_boxes.begin() + boxes; };
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if (is_message_box(box) && (screen.columns(grid) == 1 || screen.columns(grid) == 7)) {
            if (b.message >= 0) return {"ambiguous", "message"};
            b.message = int(i); b.message_box = box;
        } else if (layered && is_message_box(box)) b.layers.push_back(i);
        else if (!layered && box == ScreenLayout{GuiCanvas{}}.subtitle() && screen.rows(grid) == 1 && screen.columns(grid) == 1) {
            if (b.subtitle >= 0) return {"ambiguous", "subtitle"};
            b.subtitle = int(i);
        }
        else if (box == footer_box && screen.rows(grid) == 1 && screen.columns(grid) >= 1 && screen.columns(grid) <= 6) {
            if (b.footer >= 0) return {"ambiguous", "footer"};
            b.footer = int(i);
        }
    }
    if (b.message < 0) return {"missing", "message"};
    const auto message_grid = screen.grid(b.message);
    b.rows = screen.rows(message_grid);
    // A scrollbar narrows the message column and the rows are not ours to compact.
    if (!b.rows || b.rows > 30) return {"rows", "message"};
    if (c.u8(message_grid + 0xbef)) return {"scrollbar", "message"};
    // A layer lies over exactly the message's rectangle and rows.
    for (const auto layer : b.layers) {
        const auto grid = screen.grid(layer);
        if (screen.rect(grid) != b.message_box || screen.rows(grid) != b.rows || c.u8(grid + 0xbef) || screen.columns(grid) > 8)
            return {"layer shape", "layers"};
    }
    b.layer_first.assign(b.layers.size(), b.rows);
    b.layer_last.assign(b.layers.size(), 0);
    b.first = b.rows; b.last = 0;
    // The title and subtitle are the shell's, at this canvas's width or still classic.
    const ScreenLayout shell{canvas}, classic{GuiCanvas{}};
    const ScreenRect kept[]{shell.title(), shell.subtitle(), classic.title(), classic.subtitle()};
    unsigned standalone_buttons = 0;
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72);
        const int layer = b.layer_index(owner);
        if (owner == b.message || layer >= 0) {
            const unsigned row = c.u32(at + 0x24);
            if (row >= b.rows) return {"row out of range", "message"};
            b.first = std::min(b.first, row); b.last = std::max(b.last, row);
            if (layer >= 0) { b.layer_first[layer] = std::min(b.layer_first[layer], row); b.layer_last[layer] = std::max(b.layer_last[layer], row); }
            continue;
        }
        if (owner >= 0) continue;
        const auto box = screen.rect(at + 0x10);
        if (box == footer_box || box == notice_box) { b.standalone = int(i); ++standalone_buttons; continue; }
        // A control in the band between the subtitle and the panel (Select all) keeps its place above the panel's edge.
        if (layered && box.top >= 125 && box.bottom <= b.message_box.top && box.left >= b.message_box.left && box.right <= b.message_box.right) {
            b.headers.push_back(i);
            continue;
        }
        if (box == ScreenRect{0, 0, 0, 0} || box.right <= ui::token::content_left) continue;
        if (std::find(std::begin(kept), std::end(kept), box) == std::end(kept)) return {"unknown control", "standalone"};
    }
    // A message screen without a message, or with both kinds of footer, is not one this recipe knows.
    if (b.first > b.last) return {"empty", "message"};
    if (standalone_buttons > 1) return {"ambiguous", "standalone footer"};
    if (b.footer >= 0 && standalone_buttons) return {"two footers", "footer"};
    b.buttons = b.footer >= 0 ? screen.columns(screen.grid(b.footer)) : standalone_buttons;
    return {};
}

void layout_message_panel(State& s, std::uint32_t display, GuiCanvas canvas, bool layered) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = layered ? "report request" : "message screen";
    Bound b;
    if (const auto decline = bind(c, screen, canvas, layered, b)) return ui::note_decline(name, decline);

    // Geometry: rows of 28 pixels, fewer when a long message needs them to keep the buttons on the canvas. The original row
    // height is about 21 pixels; a message that cannot keep that stays as built.
    const unsigned used = b.last - b.first + 1, count = std::max(used + 2, 5u);
    if (count > 30) return ui::note_decline(name, {"too many rows", "message"});
    const ScreenLayout shell{canvas};
    const auto content = shell.content(b.message_box.top);
    const int under = b.buttons ? ui::token::section + ui::token::button_height : 0;
    const int row_height = std::min(ui::token::row_game, (content.height() - 16 - under) / int(count));
    if (row_height < 21) return ui::note_decline(name, {"rows too short", "message"});
    const int panel_height = int(count) * row_height + 16;
    const int top = content.top + std::max(0, (content.height() - panel_height - under) / 3);
    // Without buttons the footer row is computed (the dialog's band must still fit) and not used.
    const auto d = ui::dialog(canvas, {top, panel_height, ui::token::dialog_cap, {std::max(b.buttons, 1u), 0, 0}});
    if (const auto reason = ui::problem(d, canvas); !reason.empty()) return ui::note_decline(name, {reason, "dialog"});
    const auto& panel = d.panel;
    const int shift = (panel.left + panel.right - b.message_box.left - b.message_box.right) / 2;
    const int row_delta = int((count - used) / 2) - int(b.first);
    const unsigned controls = ui::control_count(screen);
    const auto message_grid = screen.grid(b.message);

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    // The columns of a seven-column panel and of the layers, as AutoGrid measures them for the builder's rectangle: the one guest
    // call before the writes, whose failure still leaves the screen as built.
    paged_screen::ColumnMap map;
    const bool columned = screen.columns(message_grid) != 1;
    if (columned) {
        screen.measure(message_grid);
        if (!map.read(c, screen, message_grid, b.message_box.width(), panel)) return ui::note_decline(name, {"columns", "message"});
    }
    std::vector<paged_screen::ColumnMap> layer_maps(b.layers.size());
    for (unsigned k = 0; k < b.layers.size(); ++k) {
        const auto grid = screen.grid(b.layers[k]);
        screen.measure(grid);
        if (!layer_maps[k].read(c, screen, grid, b.message_box.width(), panel)) return ui::note_decline(name, {"columns", "layers"});
    }
    const int header_dy = panel.top - b.message_box.top;
    const auto subtitle_before = ScreenLayout{GuiCanvas{}}.subtitle(), subtitle_after = shell.subtitle();
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72), left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        const int layer = b.layer_index(owner);
        if (owner == b.message || layer >= 0) {
            c.put32(at + 0x24, unsigned(int(c.u32(at + 0x24)) + row_delta));
            const auto& columns = layer >= 0 ? layer_maps[layer] : map;
            // Text and links carry explicit bounds measured at the original wrapping; they move together.
            if (left && right) { c.put32(at + 0x28, left + shift); c.put32(at + 0x2c, right + shift); }
            else if ((layer >= 0 || columned) && c.u32(at + 0x20) < columns.count()) {
                const auto [first_x, last_x] = columns.cell(c.u32(at + 0x20));
                c.put32(at + 0x28, first_x); c.put32(at + 0x2c, last_x);
            }
        } else if (b.subtitle >= 0 && owner == b.subtitle) {
            if (left && right) {
                const auto moved = DetailsLayout::centered_text({left, 0, right, 0}, subtitle_before, subtitle_after);
                c.put32(at + 0x28, moved.left); c.put32(at + 0x2c, moved.right);
            }
        } else if (std::find(b.headers.begin(), b.headers.end(), i) != b.headers.end()) {
            // Right-half controls follow the panel's right edge and left-half ones its left edge; both stay as far above it as before.
            const auto box = screen.rect(at + 0x10);
            const int dx = (box.left + box.right) / 2 >= (b.message_box.left + b.message_box.right) / 2 ? panel.right - b.message_box.right
                                                                                                         : panel.left - b.message_box.left;
            const bool mirrored = left == box.left && right == box.right;
            screen.write(at + 0x10, {box.left + dx, box.top + header_dy, box.right + dx, box.bottom + header_dy});
            if (mirrored) { c.put32(at + 0x28, left + dx); c.put32(at + 0x2c, right + dx); }
            if (c.i32(at + 0x30) || c.i32(at + 0x34)) { c.put32(at + 0x30, c.i32(at + 0x30) + header_dy); c.put32(at + 0x34, c.i32(at + 0x34) + header_dy); }
        } else if (int(i) == b.standalone) {
            // The one standalone button takes the footer row's cell, its text drawn across it.
            const auto cell = d.row.cell[0];
            screen.write(at + 0x10, cell);
            c.put32(at + 0x28, cell.left); c.put32(at + 0x2c, cell.right);
            c.put32(at + 0x30, cell.top); c.put32(at + 0x34, cell.bottom);
        }
    }
    // Rows beyond the compacted table do not exist any more.
    commit.rows(message_grid, panel, count, ui::Commit::UsedRows{b.first + unsigned(row_delta), b.last + unsigned(row_delta)});
    for (unsigned k = 0; k < b.layers.size(); ++k) {
        const bool marked = b.layer_first[k] <= b.layer_last[k];
        commit.rows(screen.grid(b.layers[k]), panel, count,
                    marked ? std::optional(ui::Commit::UsedRows{unsigned(int(b.layer_first[k]) + row_delta), unsigned(int(b.layer_last[k]) + row_delta)})
                           : std::nullopt);
    }
    if (b.subtitle >= 0) commit.grid(screen.grid(unsigned(b.subtitle)), subtitle_after);
    if (b.footer >= 0) commit.button_row(unsigned(b.footer), d.row, controls);
}
}

void layout_message_screen(State& s, std::uint32_t display, GuiCanvas canvas) { layout_message_panel(s, display, canvas, false); }
void layout_report_request(State& s, std::uint32_t display, GuiCanvas canvas) { layout_message_panel(s, display, canvas, true); }
}

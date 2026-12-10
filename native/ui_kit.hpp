#pragma once
#include "form_layout.hpp"
#include <array>
#include <span>
#include <string_view>

// The New Screens kit (docs/new-screens-framework.md). Layer 1, this header: tokens, a pooled track solver and the
// geometry blocks (`dialog`, `buttons`). Everything here is pure: a canvas and a few counts in, named rectangles and a
// `fits` flag out, with no guest access, so it can be checked in microseconds at any canvas. The binding and commit
// layers, which read and write the guest's display, are in ui_kit_screen.hpp.
namespace cm::aot::ui {
namespace token {
// Spacing.
inline constexpr int margin = 10;        // between a panel's edge and its content
inline constexpr int gap = 6;            // between neighbouring cells
inline constexpr int section = 10;       // between a panel and its footer, between groups
inline constexpr int inset = 10;         // the closest a control may come to the canvas's edge
// The content area runs from the career menu (x 110) to the right edge less 20, as the original's screens do.
inline constexpr int content_left = 110;
inline constexpr int content_right = 20;
inline constexpr int title = 45;
// Rows: game tables (bounded by what fits) and host lists.
inline constexpr int row_game = 28;
inline constexpr int row_host = 24;
// Buttons: one height; the width follows the text and is clamped, equal within a row.
inline constexpr int button_height = 35;
inline constexpr int button_min = 150;
inline constexpr int button_max = 190;
inline constexpr int button_pad = 24;    // either side of the text
inline constexpr int button_floor = 100; // a row squeezed by a narrow canvas never goes below this
// Panel caps.
inline constexpr int dialog_cap = 800;
inline constexpr int table_cap = 960;
inline constexpr int form_cap = 1000;
inline constexpr int form_wide_cap = 1320;
}

// The pooled track solver: `form_tracks` without a heap allocation once the pool has grown to the largest track list.
// Writes at most `out.size()` rectangles and returns how many tracks there are.
std::size_t solve(ScreenRect available, std::span<const FormTrack> tracks, bool horizontal, std::span<ScreenRect> out);
template <std::size_t N>
std::array<ScreenRect, N> track_array(ScreenRect available, const std::array<FormTrack, N>& tracks, bool horizontal) {
    std::array<ScreenRect, N> out{};
    solve(available, tracks, horizontal, out);
    return out;
}

inline constexpr unsigned max_buttons = 6;
// A footer's buttons. `leading` of the `count` cells are a utility cluster at the band's left edge (a pager, "None");
// the rest are the trailing group, flush right, in the original's order (the affirmative button last).
struct ButtonSpec {
    unsigned count = 2;
    unsigned leading = 0;
    int text_px = 0;   // the widest label's width in pixels, 0 when unknown (the minimum width then applies)
};
struct ButtonRow {
    std::array<ScreenRect, max_buttons> cell{};
    unsigned count = 0, leading = 0;
    ScreenRect band{}, trailing{};   // the trailing group's bounding rectangle (what one footer grid takes)
    int width = 0;                   // one cell
    bool fits = false;               // the cells fit the band at no less than `token::button_floor`
};
// The width of one button for a label of `text_px` pixels.
int button_width(int text_px);
ButtonRow buttons(ScreenRect band, ButtonSpec);
// Empty when the row is well formed: 1-6 cells of equal width (+-1), one top and bottom, the token height, in order, not
// overlapping, inside the band, the trailing group flush right, none narrower than the floor.
std::string_view problem(const ButtonRow&);

// A centered, capped panel with a button footer under it.
struct DialogSpec {
    int top = 145;               // the panel's top
    int height = 390;            // the panel's height (its content rows decide it)
    int cap = token::dialog_cap;
    ButtonSpec footer{};
};
struct Dialog {
    bool fits = false;           // panel and footer fit between `top` and the canvas's bottom inset
    ScreenRect area{};           // where the panel may go
    int cap = token::dialog_cap;
    ScreenRect panel{}, footer{};
    ButtonRow row{};
};
Dialog dialog(GuiCanvas, DialogSpec);
std::string_view problem(const Dialog&, GuiCanvas);

// A table screen's panel (the paged family: Back/Next history screens): centered, capped, at least the builder's height and
// as tall as its rows at the game's row height can use, with the footer row in the canvas's bottom band, right-aligned to
// the panel, so Back and Next stay where the hand expects them whatever the table's length.
struct TableSpec {
    int top = 140;               // the panel's top (the builder's, carried by the shell)
    int min_height = 405;        // the builder's height: a short table keeps the classic panel
    unsigned rows = 19;          // the grid's rows, at token::row_game each plus the grid's padding
    int cap = token::table_cap;
    ButtonSpec footer{};
};
struct Table {
    bool fits = false;           // the panel ends above the footer band
    ScreenRect area{};           // where the panel may go
    int cap = token::table_cap;
    ScreenRect panel{}, footer{};
    ButtonRow row{};
};
Table table(GuiCanvas, TableSpec);
std::string_view problem(const Table&, GuiCanvas);

// A form panel (search filters, Game Settings, the training dialogs): centered in its area and capped, holding top to bottom
// a title band, an optional toolbar band (a leading and a trailing cell), the body with the fields inset in it, and the
// footer's buttons inside the panel's bottom edge, right-aligned. The field rows are the builder's AutoGrid rows; the form
// only gives them their rectangle.
struct FormSpec {
    ScreenRect area{};            // where the panel may go (the screen's own: modals take more of the canvas than pages)
    int cap = token::form_cap;    // the panel's width
    int height = 500;             // the panel's wanted height (its rows decide it); the area clamps it
    int toolbar = 20;             // the toolbar band's height, 0 for none
    int toolbar_leading = 250, toolbar_trailing = 125;
    int min_body = 100;           // a shorter body does not fit (the area clamps the height)
    ButtonSpec footer{};
};
struct Form {
    bool fits = false;            // the body is at least `min_body` tall and the buttons fit
    ScreenRect area{};
    int cap = token::form_cap;
    ScreenRect panel{}, title{}, toolbar_leading{}, toolbar_trailing{}, body{}, fields{}, footer{};
    ButtonRow row{};
};
// The body's inset from the panel's sides, and the fields' inset in the body.
inline constexpr int form_body_inset = 2 * token::margin;
inline constexpr int form_field_inset = 5;
Form form(FormSpec);
std::string_view problem(const Form&, GuiCanvas);

// A list and a reading pane (the news inbox): stacked in an area narrower than `side_by_side_from`, side by side from
// it. Stacked, the list is a bounded band at the top (extra height goes to the reading body) and the pane is the full
// width under it; side by side, the list is a bounded column at the left, as tall as the area, and the pane fills the
// rest. The pane holds, top to bottom, a toolbar, a heading and the body.
// Side by side, each pane keeps at least the classic list's width (670: 110-780), so the original's headlines and the
// reading text never get a narrower column than at 800x600: the area must hold two of them and the gap between (a 1480
// canvas). Narrower, the panes stack as the original does.
inline constexpr int split_classic_width = 780 - 110;
inline constexpr int split_side_by_side = 2 * split_classic_width + token::section;
struct SplitSpec {
    int side_by_side_from = split_side_by_side;
    int list_min = 90, list_max = 360;   // the list's height when stacked
    int list_width_min = split_classic_width, list_width_max = 760;
    int list_share = 42;                 // percent of the area's width for the list when side by side, then clamped
    int toolbar = 20, heading = 35;
    int body_min = 215;                  // a shorter body does not fit
    int gap = 5;                         // between the pane's bands, and between the list and the pane when stacked
};
struct Split {
    bool fits = false;
    bool side_by_side = false;
    ScreenRect area{}, list{}, pane{}, toolbar{}, heading{}, body{};
};
Split split(ScreenRect area, SplitSpec = {});
std::string_view problem(const Split&, GuiCanvas);

// Equal cells (choice grids, the number palette, a calendar, a tab bar): `rows` by `columns` in an area, `row_gap` and
// `column_gap` apart. The block is the area's width up to `cap`, centered across it; its height is the rows' at `row_max`
// each (0: the rows share the area's whole height), no taller than the area, at the area's top or centered down it. Cells
// are equal to a pixel: the first `width % columns` columns (and rows) take the extra one.
inline constexpr unsigned grid_max = 32;
struct GridSpec {
    unsigned rows = 1, columns = 1;
    int row_gap = 0, column_gap = 0;
    int row_min = 0, row_max = 0;   // a row's height bounds; a row lower than `row_min` does not fit
    int column_min = 0;             // a narrower column does not fit
    int cap = 0;                    // the block's widest, 0 for the area's width
    bool center_vertically = false;
};
struct CellGrid {
    bool fits = false;
    ScreenRect area{}, block{};
    unsigned rows = 0, columns = 0;
    int row_min = 0, column_min = 0, cap = 0;
    // row[r] spans the block's width, column[c] its height; a cell is where they cross.
    std::array<ScreenRect, grid_max> row{}, column{};
    ScreenRect cell(unsigned r, unsigned c) const { return {column[c].left, row[r].top, column[c].right, row[r].bottom}; }
};
CellGrid grid(ScreenRect area, GridSpec);
// Empty when the grid is well formed: 1-32 rows and columns, inside the area and the canvas's inset, no wider than its cap
// and centered across the area, cells equal (+-1), in order, gaps kept, none smaller than the spec's minimums.
std::string_view problem(const CellGrid&, GuiCanvas);

// A tab bar: one row of `count` tabs, `token::tab_height` tall, across `bar`. AutoGrid sizes the tabs (by their text, or
// equal when the screen flags the columns); the cells here are the equal split, and the bar fits when every tab could
// have `min_width`. The bars sit where the original's do: under the title bars (80) and, for screens with a second bar,
// either under their panel or in the canvas's lower band (h-90 to h-55), as wide as the screen makes them.
namespace token {
inline constexpr int tab_height = 35;
inline constexpr int tabs_top = 80;
}
struct TabSpec {
    unsigned count = 2;
    int min_width = 60;
};
CellGrid tabs(ScreenRect bar, TabSpec);
inline ScreenRect upper_tab_bar(int left, int right) { return {left, token::tabs_top, right, token::tabs_top + token::tab_height}; }
inline ScreenRect lower_tab_bar(GuiCanvas canvas, int left, int right) {
    return {left, canvas.height - 90, right, canvas.height - 90 + token::tab_height};
}
inline ScreenRect tab_bar_under(ScreenRect panel, int gap = token::section) {
    return {panel.left, panel.bottom + gap, panel.right, panel.bottom + gap + token::tab_height};
}
// Empty when the bar is one row of 1-32 tabs, `token::tab_height` tall, inside the canvas, no tab under its minimum.
std::string_view problem_tabs(const CellGrid&, GuiCanvas);

// A profile page (player and staff profiles, Compare Players): a panel centered in the content area and capped, its tables
// stacked from `area.top` in the classic order with the classic gaps between them, every row one pitch (the room the rows
// share, at most `max_pitch`), then a line (the job title, the positions) `line_gap` under the last table and the footer's
// buttons `footer_gap` under that line, right-aligned to the panel. `reserve` is the room kept under the tables when the
// pitch is chosen (the line and what the screen keeps free above the canvas's bottom band).
inline constexpr unsigned details_max = 8;
namespace token {
inline constexpr int details_cap = 1500;
inline constexpr int details_pitch = 32;
}
struct DetailsSpec {
    ScreenRect area{};                       // left/right: where the panel may go; top: the first table's; bottom: the content's
    std::array<int, details_max> rows{};     // each table's rows
    std::array<int, details_max> gap{};      // the classic gap above each table but the first
    unsigned count = 1;
    int cap = token::details_cap, max_pitch = token::details_pitch;
    int reserve = 35;
    int line_gap = 5, line = 30, footer_gap = 10;
    unsigned buttons = 2;
};
struct Details {
    bool fits = false;
    ScreenRect area{}, panel{};              // panel: the tables' width, from the first table's top to the line's bottom
    int pitch = 0, cap = token::details_cap, max_pitch = token::details_pitch;
    unsigned count = 0;
    std::array<ScreenRect, details_max> table{};
    ScreenRect line{};
    ButtonRow row{};
};
Details details(DetailsSpec);
// Empty when the page is well formed: 1-8 tables across the panel, in order, gaps kept, each its rows at one pitch of at
// least a pixel and at most the cap, the panel capped, centered, inside the canvas, the line under the last table and the
// buttons a well-formed row under the line.
std::string_view problem(const Details&, GuiCanvas);

// `box` carried from the classic rectangle `from` to `to`, each edge in proportion, rounded to the nearest pixel. The
// decorations and explicit text bounds a builder drew inside a panel follow the panel this way.
ScreenRect map(ScreenRect box, ScreenRect from, ScreenRect to);
}

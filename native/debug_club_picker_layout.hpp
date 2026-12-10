#pragma once
#include "form_layout.hpp"
#include <array>

namespace cm::aot {
// The club picker of God Mode (Add team, Move to...): a title, a filter bar (continent and nation steppers, a search
// field), a table of clubs with a heading row, and a footer (pager, a message line, Cancel and Select). This is the
// pure geometry in the game's own coordinates, laid out with the same Yoga tracks as the God Mode switches
// (debug_options_layout.cpp); the drawing, texts and actions stay with match_debugging.cpp.
struct ClubPickerMetrics {
    int title = 45, margin = 10, gap = 6, field = 28, heading = 24, row = 24, footer = 35;  // the footer is the kit's button height
    int minimum_wide = 960;                 // the available width that puts the filters on one line
    int narrow_width = 660, wide_width = 1000;
    int minimum_rows = 4;                   // fewer rows than this cannot show a useful list
};
inline constexpr unsigned club_picker_columns = 4;  // club, nation, reputation, control
struct ClubPickerLayout {
    ScreenRect background, panel, title;
    ScreenRect continent_label, continent_previous, continent_name, continent_next;
    ScreenRect nation_label, nation_previous, nation_name, nation_next;
    ScreenRect search_label, search_field, search_clear;
    ScreenRect count;                                    // "N clubs" / what the list shows
    std::array<ScreenRect, club_picker_columns> heading;  // the heading cells, left to right
    ScreenRect body;                                     // the rows' area
    unsigned rows = 0, columns = 1;                      // rows per page; filter lines (1 wide, 2 classic)
    ScreenRect previous, page, next, message, cancel, select;
    // The cell of a table row (0 .. rows - 1) and column (0 .. 3).
    ScreenRect cell(unsigned row, unsigned column) const {
        return {heading[column].left, body.top + int(row) * row_height, heading[column].right, body.top + int(row + 1) * row_height};
    }
    int row_height = 24;
};
ClubPickerLayout club_picker_layout(GuiCanvas canvas, ClubPickerMetrics metrics = {});

// Forced Results (God Mode's list of teams whose results are forced): a panel with its title, the Add team button and the
// count on one line, a hint, the pitch backdrop holding the table (a heading row and the rows: team, win, draw, loss,
// remove), the pair hint and the footer (Back, the page, Previous, Next); with no team, two centred lines on the pitch;
// when a removal is confirmed, a question, the team's name, a note and Remove/Cancel. At 800x600 every rectangle is the
// classic one (the panel 110-789 x 50-549, twelve rows); on a larger canvas the panel is centred right of the career menu,
// at most 1000 x 900, every part keeps its offset from the panel's edges and the rows (24 px, at most AutoGrid's 30) take
// the extra height.
struct ForcedResultsLayout {
    ScreenRect background, panel, title, add, count, hint, pitch, heading, body, pair_hint, footer;
    ScreenRect empty_title, empty_text;
    ScreenRect confirm_question, confirm_name, confirm_text, confirm_yes, confirm_no;
    unsigned rows = 12;
};
ForcedResultsLayout forced_results_layout(GuiCanvas canvas);
// Empty when the layout is sound: the panel inside the canvas's 10 px margin and right of the career menu, every part
// inside the panel, the table inside the pitch, 1 to 30 rows of at least 20 px.
std::string_view forced_results_problem(const ForcedResultsLayout&, GuiCanvas canvas);
}

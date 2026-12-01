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
}

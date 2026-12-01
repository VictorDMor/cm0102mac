#include "debug_club_picker_layout.hpp"
#include "ui_kit.hpp"
#include <algorithm>

namespace cm::aot {
ClubPickerLayout club_picker_layout(GuiCanvas canvas, ClubPickerMetrics m) {
    ClubPickerLayout out;
    out.row_height = m.row;
    out.background = {0, 0, canvas.width - 1, canvas.height - 1};
    // The area right of the career menu and under the screen's top edge, as the other God Mode dialogs use.
    const ScreenRect area{110, 30, canvas.width - 20, canvas.height - 30};
    const bool wide = area.width() >= m.minimum_wide;
    out.columns = wide ? 1 : 2;
    const int panel_width = std::min(area.width(), wide ? m.wide_width : m.narrow_width);
    constexpr int panel_height_limit = 660;
    const int panel_height = std::min(area.height(), panel_height_limit);
    const std::array<FormTrack, 3> across{{{0, 1}, {panel_width}, {0, 1}}};
    const std::array<FormTrack, 3> down{{{0, 1}, {panel_height}, {0, 1}}};
    const auto sides = form_tracks(area, across, true);
    const auto bands = form_tracks(area, down, false);
    out.panel = {sides[1].left, bands[1].top, sides[1].right, bands[1].bottom};

    // Top to bottom inside a margin: title, the filter lines, the count, the heading row, the rows (the growing
    // track) and the footer line.
    const std::array<FormTrack, 3> inset{{{m.margin}, {0, 1}, {m.margin}}};
    const auto inner_columns = form_tracks(out.panel, inset, true);
    const ScreenRect inner{inner_columns[1].left, out.panel.top, inner_columns[1].right, out.panel.bottom};
    std::vector<FormTrack> stack{{m.margin}, {m.title}, {m.gap}};
    stack.push_back({m.field});                    // filters, first line
    if (!wide) { stack.push_back({m.gap}); stack.push_back({m.field}); }  // filters, second line
    stack.insert(stack.end(), {{m.gap}, {m.heading}, {m.heading}, {m.minimum_rows * m.row, 1}, {m.gap}, {m.footer}, {m.margin}});
    const auto rows = form_tracks(inner, stack, false);
    std::size_t at = 1;
    out.title = rows[at++];
    ++at;  // gap
    const ScreenRect first_line = rows[at++];
    ScreenRect second_line = first_line;
    if (!wide) { ++at; second_line = rows[at++]; }
    ++at;  // gap
    out.count = rows[at++];
    const ScreenRect heading_row = rows[at++];
    out.body = rows[at++];
    ++at;  // gap
    const ScreenRect footer_row = rows[at];
    out.rows = unsigned(std::max(0, out.body.height() / m.row));
    out.body.bottom = out.body.top + int(out.rows) * m.row;

    // Filters. Wide: continent, nation and search on one line; classic: continent and nation share the first line
    // and the search takes the second.
    constexpr int label = 92, step = 30, clear = 80, gap = 6;
    const auto stepper = [&](ScreenRect line, ScreenRect& l, ScreenRect& previous, ScreenRect& name, ScreenRect& next) {
        const std::array<FormTrack, 4> tracks{{{label}, {step}, {60, 1}, {step}}};
        const auto cells = form_tracks(line, tracks, true);
        l = cells[0]; previous = cells[1]; name = cells[2]; next = cells[3];
    };
    if (wide) {
        const std::array<FormTrack, 5> line{{{0, 1}, {gap}, {0, 1}, {gap}, {0, 1}}};
        const auto thirds = form_tracks(first_line, line, true);
        stepper(thirds[0], out.continent_label, out.continent_previous, out.continent_name, out.continent_next);
        stepper(thirds[2], out.nation_label, out.nation_previous, out.nation_name, out.nation_next);
        const std::array<FormTrack, 3> search{{{label}, {60, 1}, {clear}}};
        const auto cells = form_tracks(thirds[4], search, true);
        out.search_label = cells[0]; out.search_field = cells[1]; out.search_clear = cells[2];
    } else {
        const std::array<FormTrack, 3> line{{{0, 1}, {gap}, {0, 1}}};
        const auto halves = form_tracks(first_line, line, true);
        stepper(halves[0], out.continent_label, out.continent_previous, out.continent_name, out.continent_next);
        stepper(halves[2], out.nation_label, out.nation_previous, out.nation_name, out.nation_next);
        const std::array<FormTrack, 3> search{{{label}, {60, 1}, {clear}}};
        const auto cells = form_tracks(second_line, search, true);
        out.search_label = cells[0]; out.search_field = cells[1]; out.search_clear = cells[2];
    }

    // The table's columns, shared by the heading cells and every row.
    const std::array<FormTrack, 4> table{{{180, 1}, {wide ? 200 : 130}, {80}, {wide ? 150 : 110}}};
    const auto columns = form_tracks(out.body, table, true);
    for (unsigned i = 0; i < club_picker_columns; ++i) out.heading[i] = {columns[i].left, heading_row.top, columns[i].right, heading_row.bottom};

    // Footer: pager at the left, the message line in the middle, Cancel and Select at the right as the kit's button row.
    // The row takes its natural width (150-190 a cell) unless the narrow panel needs the room for the pager and a
    // 60 px message; then the cells shrink, down to the kit's floor.
    const int pager = 100 + 90 + 100, spare = 2 * gap + 60;
    const ScreenRect available{std::max(footer_row.left, footer_row.right - std::max(0, footer_row.width() - pager - spare)),
                               footer_row.top, footer_row.right, footer_row.bottom};
    const auto row = ui::buttons(available, {2});
    const ScreenRect left_part{footer_row.left, footer_row.top, row.trailing.left, footer_row.bottom};
    const std::array<FormTrack, 6> foot{{{100}, {90}, {100}, {gap}, {60, 1}, {gap}}};
    const auto cells = form_tracks(left_part, foot, true);
    out.previous = cells[0]; out.page = cells[1]; out.next = cells[2];
    out.message = cells[4]; out.cancel = row.cell[0]; out.select = row.cell[1];
    return out;
}
}

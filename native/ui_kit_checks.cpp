// Pure checks of the New Screens kit's geometry (ui_kit.hpp): the dialog and the button row at every canvas of the
// sweep, mutants that their validators must refuse, the God Mode and club-picker footers on the kit's row, the geometry
// time and that a steady-state solve allocates nothing. No guest, no snapshot.
#include "debug_club_picker_layout.hpp"
#include "club_squad_layout.hpp"
#include "debug_options_layout.hpp"
#include "ui_kit.hpp"
#include <yoga/Yoga.h>
#include <cmath>
#include <memory>
#include <random>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::size_t allocations = 0;
}
void* operator new(std::size_t size) {
    ++allocations;
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace cm::aot;

namespace {
void require(bool ok, const std::string& message) { if (!ok) throw std::runtime_error(message); }
template <class F> void require_refused(F&& check, const char* mutant) {
    require(!check().empty(), std::string("the validator accepted the mutant: ") + mutant);
}
std::string size_text(GuiCanvas c) { return std::to_string(c.width) + "x" + std::to_string(c.height); }

std::vector<GuiCanvas> canvases() {
    std::vector<GuiCanvas> sizes{{800, 600}, {801, 601}, {800, 900}, {1440, 600}, {1280, 900}, {3200, 1800}, {1000, 770},
                                 {1024, 768}, {1800, 1035}, {1512, 982}};
    for (const int height : {600, 770, 1035, 1500})
        for (int width = 800; width <= 2000; width += 40) sizes.push_back({width, height});
    return sizes;
}

// A scrollbar replaces the rightmost 22 pixels of the heading, never a
// field. The classic canvas deliberately retains the game's own layout.
void squad_geometry() {
    using namespace ui::squad;
    Spec spec{.menus = {2, 1, 0, 2},
              .menu_text = {75, 87, 0, 100},
              .title_text = 105,
              .shortcut_text = 112,
              .filter_text = {92, 74, 45, 47, 62, 72, 88, 102},
              .filters = 8,
              .players = 47,
              .fields = 7,
              .lineup = true};
    const auto check = [](GuiCanvas size, const Spec& s) {
        const auto p = arrange(size, s);
        if (size.original()) {
            require(!p.fits, "Classic club layout was replaced");
            return;
        }
        require(p.fits, "Squad did not fit an adaptive canvas");
        const auto panel = ScreenLayout{size}.page(1600, 125);
        std::vector<ScreenRect> parts{p.count, p.header, p.list};
        if (p.title.width()) parts.push_back(p.title);
        if (p.switch_view.width()) parts.push_back(p.switch_view);
        if (s.lineup) parts.push_back(p.lineup);
        for (unsigned i = 0; i < max_menus; ++i)
            if (s.menus[i]) {
                require(p.menus[i].width() >= int(s.menus[i]) * s.menu_text[i], "Clipped club popup");
                parts.push_back(p.menus[i]);
            }
        for (unsigned i = 0; i < s.filters; ++i) {
            require(p.filters[i].width() >= s.filter_text[i] + 16, "Clipped filter");
            parts.push_back(p.filters[i]);
        }
        for (unsigned i = 0; i < parts.size(); ++i) {
            const auto a = parts[i];
            require(a.left >= panel.left && a.top >= 125 && a.right <= panel.right && a.bottom <= size.height - 100 &&
                        a.width() > 0 && a.height() >= 21,
                    "Club control crossed page or tab bar");
            for (unsigned j = 0; j < i; ++j) {
                const auto b = parts[j];
                require(a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top,
                        "Club control overlaps another");
            }
        }
        require(p.rows >= 8 && p.rows <= 30 && p.list.height() >= int(p.rows) * 21 &&
                    p.list.height() <= int(p.rows) * 36,
                "Club row height or count exceeds the table limits");
        require(p.header.right == p.list.right - (s.players > p.rows ? 22 : 0) && p.header.bottom < p.list.top,
                "Scrollbar gutter");
        int x = p.header.left;
        for (unsigned col = 0; col < (s.fields ? s.fields : detail_fields); ++col) {
            const auto r = p.fields[col];
            require(r.left == x && r.top == p.header.top && r.bottom == p.header.bottom,
                    "Broken table headings");
            if (!s.fields && !s.detail_weight[col])
                require(r.width() == 0, "Hidden detail field acquired space");
            else
                require(r.width() > 0 && r.width() >= s.detail_text[col], "Body label lost space");
            x = r.right;
        }
        require(x == p.header.right && p.fields[2].width() >= 150, "Club columns lost width");
    };
    for (const auto size : canvases()) {
        check(size, spec);
        auto extra = spec;
        extra.fields = 8;
        extra.filter_text[0] = 150; // force two filter bands on smaller canvases
        extra.menus[2] = 1;
        extra.menu_text[2] = 74;
        check(size, extra);
        auto visiting = spec;
        visiting.lineup = false;
        visiting.fields = 0;
        visiting.menus = {1, 0, 0, 1};
        visiting.players = 0;
        visiting.detail_weight = {5, 5, 24, 14, 10, 12, 6, 6, 6, 0, 0, 0, 10};
        visiting.detail_text = {32, 32, 155, 64, 52, 74, 30, 30, 40, 0, 0, 0, 54};
        check(size, visiting);
        visiting.players = 47;
        visiting.detail_weight = {5, 5, 24, 6, 6, 6, 6, 6, 6, 6, 6, 6, 10};
        visiting.detail_text = {32, 32, 155, 36, 36, 36, 36, 36, 36, 36, 36, 36, 54};
        check(size, visiting);
    }
    for (const int height : {739, 740, 839, 840}) check({801, height}, spec);
    for (auto bad : {0u, 4u, 9u}) {
        spec.filters = bad;
        require(!arrange({1280, 900}, spec).fits, "Unrecognised filter set accepted");
    }
    spec.filters = 8;
    spec.fields = 9;
    require(!arrange({1280, 900}, spec).fits, "Unrecognised overview accepted");
    spec.fields = 0;
    require(!arrange({1280, 900}, spec).fits, "Details without a name column accepted");
    spec.detail_weight[2] = 24;
    spec.detail_text[3] = 32;
    require(!arrange({1280, 900}, spec).fits, "Label in a hidden field accepted");
    spec.detail_weight[3] = 6;
    spec.detail_text[2] = 690;
    require(!arrange({801, 601}, spec).fits, "Detail fields allowed to overflow");
    spec.fields = 7;
    spec.filter_text[2] = 3000;
    require(!arrange({1280, 900}, spec).fits, "Filter wider than the panel accepted");
}

// The club picker's parts: none may overlap another or leave the panel (the same rule the debugging checks apply).
std::string picker_problem(const ClubPickerLayout& l) {
    std::vector<ScreenRect> parts{l.title, l.continent_label, l.continent_previous, l.continent_name, l.continent_next,
        l.nation_label, l.nation_previous, l.nation_name, l.nation_next, l.search_label, l.search_field, l.search_clear,
        l.count, l.body, l.previous, l.page, l.next, l.message, l.cancel, l.select};
    for (const auto& h : l.heading) parts.push_back(h);
    const auto overlap = [](ScreenRect a, ScreenRect b) { return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom; };
    for (unsigned i = 0; i < parts.size(); ++i) {
        const auto p = parts[i];
        if (p.width() <= 0 || p.height() <= 0) return "empty part " + std::to_string(i);
        if (p.left < l.panel.left || p.top < l.panel.top || p.right > l.panel.right || p.bottom > l.panel.bottom) return "part outside the panel " + std::to_string(i);
        for (unsigned j = i + 1; j < parts.size(); ++j)
            if (overlap(p, parts[j])) return "parts " + std::to_string(i) + " and " + std::to_string(j) + " overlap";
    }
    return {};
}

// The solver as form_layout.cpp had it before the pool: a fresh config and nodes for every call. The pooled one must give the
// same rectangles whatever it solved before (an earlier version kept a node's other-axis minimum from the last solve).
std::vector<ScreenRect> fresh_tracks(ScreenRect available, std::span<const FormTrack> tracks, bool horizontal) {
    using Node = std::unique_ptr<YGNode, decltype(&YGNodeFree)>;
    std::unique_ptr<YGConfig, decltype(&YGConfigFree)> config{YGConfigNew(), YGConfigFree};
    YGConfigSetPointScaleFactor(config.get(), 1);
    std::vector<Node> nodes;
    nodes.emplace_back(YGNodeNewWithConfig(config.get()), YGNodeFree);
    const auto root = nodes.front().get();
    YGNodeStyleSetWidth(root, float(available.width()));
    YGNodeStyleSetHeight(root, float(available.height()));
    YGNodeStyleSetFlexDirection(root, horizontal ? YGFlexDirectionRow : YGFlexDirectionColumn);
    for (const auto track : tracks) {
        nodes.emplace_back(YGNodeNewWithConfig(config.get()), YGNodeFree);
        const auto child = nodes.back().get();
        YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
        YGNodeStyleSetFlexBasis(child, float(track.minimum));
        YGNodeStyleSetFlexGrow(child, track.grow);
        if (horizontal) {
            YGNodeStyleSetMinWidth(child, float(track.minimum));
            if (track.maximum) YGNodeStyleSetMaxWidth(child, float(track.maximum));
        } else {
            YGNodeStyleSetMinHeight(child, float(track.minimum));
            if (track.maximum) YGNodeStyleSetMaxHeight(child, float(track.maximum));
        }
    }
    YGNodeCalculateLayout(root, float(available.width()), float(available.height()), YGDirectionLTR);
    std::vector<ScreenRect> result;
    for (unsigned i = 0; i < tracks.size(); ++i) {
        const auto node = YGNodeGetChild(root, i);
        const int x = available.left + int(std::lround(YGNodeLayoutGetLeft(node))), y = available.top + int(std::lround(YGNodeLayoutGetTop(node)));
        result.push_back({x, y, x + int(std::lround(YGNodeLayoutGetWidth(node))), y + int(std::lround(YGNodeLayoutGetHeight(node)))});
    }
    return result;
}

void solver_matches_fresh() {
    std::mt19937 random(7);
    const auto pick = [&](int low, int high) { return int(low + random() % unsigned(high - low + 1)); };
    for (int round = 0; round < 3000; ++round) {
        std::vector<FormTrack> tracks;
        const int count = pick(1, 12);
        for (int i = 0; i < count; ++i) {
            const int minimum = pick(0, 200);
            tracks.push_back({minimum, pick(0, 3) == 0 ? float(pick(1, 3)) : 0.f, pick(0, 4) == 0 ? minimum + pick(0, 150) : 0});
        }
        const ScreenRect area{pick(0, 200), pick(0, 200), 0, 0};
        const ScreenRect box{area.left, area.top, area.left + pick(0, 1500), area.top + pick(0, 1200)};
        const bool horizontal = pick(0, 1);
        const auto expected = fresh_tracks(box, tracks, horizontal), actual = form_tracks(box, tracks, horizontal);
        require(expected == actual, "the pooled solver differs from a fresh one in round " + std::to_string(round));
    }
}

void sweep() {
    for (const auto size : canvases()) {
        const std::string at = size_text(size);
        for (unsigned count = 1; count <= ui::max_buttons; ++count) {
            const auto d = ui::dialog(size, {145, 390, ui::token::dialog_cap, {count, 0, 0}});
            require(d.fits, "the holiday-sized dialog must fit at " + at);
            const auto reason = ui::problem(d, size);
            require(reason.empty(), "dialog at " + at + " with " + std::to_string(count) + " buttons: " + std::string(reason));
            require(d.panel.width() == std::min(800, size.width - 130), "capped panel width at " + at);
            // Two classic buttons are 150 wide when the text is short and never above 190.
            if (count == 2) require(d.row.width == 150 && d.row.trailing.width() == 300, "two short buttons are 150 wide at " + at);
        }
        // A paged table: the classic panel at least, the rows' height at most what the canvas leaves, Back/Next at the bottom.
        for (const unsigned rows : {5u, 19u, 30u}) {
            const auto t = ui::table(size, {140, 405, rows, ui::token::table_cap, {2, 0, 0}});
            const auto reason = ui::problem(t, size);
            require(reason.empty(), "table at " + at + " with " + std::to_string(rows) + " rows: " + std::string(reason));
            require(t.panel.width() == std::min(960, size.width - 130) && t.panel.height() >= 405 &&
                    t.panel.height() <= std::max(405, int(rows) * 28 + 16) && t.row.trailing.width() == 300,
                    "table panel and footer at " + at);
        }
        // Forms: the search filters' (wide, with a toolbar), Game Settings' (760) and a training dialog's (no toolbar, the
        // whole canvas). Each centered, capped, with the Cancel/OK pair of 150s at the panel's corner.
        struct FormCase { const char* name; ui::FormSpec spec; };
        const FormCase forms[]{
            {"filters", {.area = {110, 50, size.width - 20, size.height - 50}, .cap = ui::token::form_wide_cap,
                         .height = std::min(499 + size.height - 600, 14 * 32 + 170), .footer = {2, 0, 0}}},
            {"settings", {.area = {110, 30, size.width - 20, size.height - 30}, .cap = 760, .height = 19 * 28 + 165,
                          .toolbar_leading = 390, .footer = {2, 0, 0}}},
            {"training", {.area = {24, 20, size.width - 24, size.height - 20}, .cap = 1120, .height = 400, .toolbar = 0, .footer = {2, 0, 0}}}};
        for (const auto& [name, spec] : forms) {
            const auto f = ui::form(spec);
            const auto reason = ui::problem(f, size);
            require(reason.empty(), std::string(name) + " form at " + at + ": " + std::string(reason));
            require(f.panel.width() == std::min(spec.cap, spec.area.width()) && f.panel.height() == std::min(spec.height, spec.area.height()) &&
                    f.row.trailing.width() == 300 && f.row.trailing.right == f.panel.right - 10 && f.body.left == f.panel.left + 20 &&
                    f.fields.height() >= 100, std::string(name) + " form's panel, body and footer at " + at);
        }
        // List plus pane (the news inbox's area): stacked as the reading layout always was below a 1480 canvas, side by side
        // from it with both panes at least the classic list's 670.
        {
            const ScreenRect area{110, 125, size.width - 20, size.height - 100};
            const auto p = ui::split(area);
            const auto reason = ui::problem(p, size);
            if (area.height() >= 90 + 5 + 280) require(reason.empty(), "split at " + at + ": " + std::string(reason));
            require(p.side_by_side == (size.width >= 1480), "split chooses its arrangement by the width at " + at);
            if (!p.side_by_side) {
                const std::array<FormTrack, 7> old{{{90, 1, 360}, {5}, {20}, {5}, {35}, {5}, {215, 2}}};
                const auto bands = form_tracks(area, old, false);
                require(p.list == bands[0] && p.toolbar == bands[2] && p.heading == bands[4] && p.body == bands[6],
                        "stacked split is the reading layout at " + at);
            } else {
                require(p.list.width() >= 670 && p.list.width() <= 760 && p.pane.left == p.list.right + 10 &&
                        p.body.width() >= 670, "side-by-side widths at " + at);
            }
        }
        // Equal cells: the setup choices (up to 1120 wide, rows 44-66, centered down the content area), the squad numbers'
        // palette (two rows of 25 across a 960 panel) and the holiday calendar (seven by eight in the dialog's list).
        {
            ScreenRect content{110, 145, size.width - 20, size.height - 10 - 35 - 10 - 10};
            for (const unsigned used : {1u, 5u, 7u}) {
                const auto g = ui::grid(content, {.rows = used, .columns = 3, .row_gap = 8, .column_gap = 10, .row_min = 44, .row_max = 66,
                                                  .column_min = 100, .cap = 1120, .center_vertically = true});
                const auto reason = ui::problem(g, size);
                require(reason.empty(), "choice grid at " + at + ": " + std::string(reason));
                require(g.block.width() == std::min(1120, content.width()) &&
                        g.block.height() == std::min(content.height(), int(used) * 66 + int(used - 1) * 8) &&
                        std::abs((g.block.top - content.top) - (content.bottom - g.block.bottom)) <= 1, "choice grid's block at " + at);
                // Equal to the tracks it replaces, to a pixel.
                std::vector<FormTrack> across{{0, 1}, {10}, {0, 1}, {10}, {0, 1}};
                const auto old = form_tracks(g.block, across, true);
                for (unsigned c = 0; c < 3; ++c)
                    require(std::abs(old[c * 2].left - g.column[c].left) <= 1 && std::abs(old[c * 2].right - g.column[c].right) <= 1,
                            "choice grid's columns are the old tracks at " + at);
            }
            const int panel = std::min(960, size.width - 130);
            const ScreenRect strip{110, 171, 110 + panel, 171 + 50};
            const auto palette = ui::grid(strip, {.rows = 2, .columns = 25, .row_gap = 2, .row_min = 24, .row_max = 24, .column_min = 24});
            require(ui::problem(palette, size).empty() && palette.row[0] == ScreenRect{strip.left, 171, strip.right, 195} &&
                    palette.row[1] == ScreenRect{strip.left, 197, strip.right, 221}, "number palette at " + at);
            const auto calendar = ui::grid({130, 250, std::min(size.width - 20, 910) - 20, 535}, {.rows = 8, .columns = 7, .row_min = 21, .column_min = 60});
            require(ui::problem(calendar, size).empty(), "calendar at " + at);
        }
        // Tab bars: across the canvas (competition, club and next-match screens), across a 960 panel, and under it.
        {
            const auto wide = ui::tabs(ui::upper_tab_bar(100, size.width - 10), {6, 60});
            const auto low = ui::tabs(ui::lower_tab_bar(size, 100, size.width - 10), {4, 60});
            const int panel = std::min(960, size.width - 130);
            const auto under = ui::tabs(ui::tab_bar_under({110, 145, 110 + panel, 400}), {4, 60});
            for (const auto* bar : {&wide, &low, &under})
                require(ui::problem_tabs(*bar, size).empty(), "tab bar at " + at + ": " + std::string(ui::problem_tabs(*bar, size)));
            require(wide.block == ScreenRect{100, 80, size.width - 10, 115} && low.block == ScreenRect{100, size.height - 90, size.width - 10, size.height - 55} &&
                    under.block == ScreenRect{110, 410, 110 + panel, 445}, "tab bars where the original's are at " + at);
        }
        // Profile pages: the player profile (12 + 7 rows, gap 5) and a staff page (one table of 16, 40 kept under it).
        {
            const ScreenRect content{110, 160, size.width - 20, size.height - 55};
            ui::DetailsSpec player{.area = content, .count = 2};
            player.rows = {12, 7}; player.gap = {0, 5};
            const auto p = ui::details(player);
            if (size.height >= 600)
                require(ui::problem(p, size).empty(), "player profile at " + at + ": " + std::string(ui::problem(p, size)));
            if (p.fits)
                require(p.panel.width() == std::min(1500, content.width()) && p.pitch == std::min(32, (content.height() - 35 - 5) / 19) &&
                        p.table[1].top == p.table[0].bottom + 5 && p.line.top == p.table[1].bottom + 5 &&
                        p.row.trailing.top == p.line.bottom + 10, "player profile's tables, line and buttons at " + at);
            ui::DetailsSpec staff{.area = content, .count = 1, .reserve = 40};
            staff.rows[0] = 16;
            const auto st = ui::details(staff);
            if (size.height >= 600) require(ui::problem(st, size).empty(), "staff page at " + at);
        }
        // Text asks for width: 100 px of text is 148 -> 150, 140 px is 188, 300 px clamps to 190.
        require(ui::button_width(0) == 150 && ui::button_width(100) == 150 && ui::button_width(140) == 188 && ui::button_width(300) == 190, "button width from text");
        // A leading cluster stays left of the trailing group, in order.
        const auto row = ui::buttons({110, 500, size.width - 20, 535}, {4, 2, 120});
        require(ui::problem(row).empty() && row.cell[1].right <= row.cell[2].left && row.cell[0].left == 110, "a pager and two buttons at " + at);
        // The God Mode and club-picker footers use the same row.
        std::vector<unsigned> groups{6, 5, 4, 7};
        const auto god = debug_options_layout(size, groups);
        require(god.footer.height() == ui::token::button_height && god.footer.width() == 2 * 150, "God Mode footer is the kit's row at " + at);
        const auto picker = club_picker_layout(size);
        require(picker_problem(picker).empty(), "club picker at " + at + ": " + picker_problem(picker));
        require(picker.cancel.height() == ui::token::button_height && picker.select.height() == ui::token::button_height &&
                picker.cancel.width() == picker.select.width() && picker.cancel.width() >= ui::token::button_floor &&
                picker.cancel.width() <= ui::token::button_max && picker.cancel.right == picker.select.left, "club picker footer is the kit's row at " + at);
        if (size.width >= 960 + 130) require(picker.cancel.width() == 150, "the wide picker's buttons are 150 wide at " + at);
        // Forced Results: sound at every size, the classic rectangles at 800x600, more rows when there is height.
        const auto forced = forced_results_layout(size);
        require(forced_results_problem(forced, size).empty(), "Forced Results at " + at + ": " + std::string(forced_results_problem(forced, size)));
        if (size.original())
            require(forced.panel == ScreenRect{110, 50, 789, 549} && forced.add == ScreenRect{125, 115, 315, 145} &&
                    forced.count == ScreenRect{325, 115, 774, 145} && forced.hint == ScreenRect{130, 147, 769, 170} &&
                    forced.pitch == ScreenRect{125, 175, 774, 485} && forced.heading == ScreenRect{130, 177, 769, 199} &&
                    forced.body == ScreenRect{130, 201, 769, 483} && forced.pair_hint == ScreenRect{130, 486, 769, 506} &&
                    forced.footer == ScreenRect{125, 509, 774, 539} && forced.title == ScreenRect{120, 60, 779, 105} &&
                    forced.empty_title == ScreenRect{145, 245, 754, 280} && forced.empty_text == ScreenRect{145, 290, 754, 355} &&
                    forced.confirm_question == ScreenRect{140, 180, 759, 215} && forced.confirm_name == ScreenRect{140, 225, 759, 270} &&
                    forced.confirm_text == ScreenRect{140, 285, 759, 325} && forced.confirm_yes == ScreenRect{245, 350, 435, 380} &&
                    forced.confirm_no == ScreenRect{465, 350, 655, 380} && forced.rows == 12, "Forced Results keeps its classic rectangles");
        if (size.height >= 900) require(forced.rows > 12, "Forced Results gains rows at " + at);
    }
    // The Forced Results check fails when the layout is wrong.
    const GuiCanvas wide{1920, 1080};
    auto forced = forced_results_layout(wide);
    require(forced_results_problem(forced, wide).empty(), "unmutated Forced Results");
    auto outside = forced; outside.footer.right = forced.panel.right + 30;
    require(!forced_results_problem(outside, wide).empty(), "Forced Results footer outside the panel accepted");
    auto crowded = forced; crowded.rows = 40;
    require(!forced_results_problem(crowded, wide).empty(), "Forced Results with 40 rows accepted");
    auto overlap = forced; overlap.add.right = forced.count.left + 10;
    require(!forced_results_problem(overlap, wide).empty(), "Forced Results Add over the count accepted");
}

void mutants() {
    const GuiCanvas size{1280, 900};
    const auto good = ui::dialog(size, {145, 390, ui::token::dialog_cap, {2, 0, 0}});
    require(ui::problem(good, size).empty(), "the unmutated dialog must pass");
    const auto shifted = [&](auto edit) { auto d = good; edit(d); return std::string(ui::problem(d, size)); };
    require_refused([&] { return shifted([](ui::Dialog& d) { d.panel.left += 5; d.panel.right += 5; }); }, "panel moved 5 px");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.panel.left = d.area.left; d.panel.right = d.area.right; }); }, "panel not capped");
    require_refused([&] { return shifted([&](ui::Dialog& d) { d.panel.right = size.width; d.footer.right = size.width; }); }, "panel at the canvas edge");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.footer.left -= 20; }); }, "footer wider than the panel");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.footer.top = d.panel.bottom - 5; }); }, "footer over the panel");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.panel.left = 20; d.panel.right = 820; d.footer.left = 20; d.footer.right = 820; }); }, "panel over the career menu");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.fits = false; }); }, "dialog flagged as not fitting");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.cell[1].left += 5; d.row.cell[1].right += 5; }); }, "a button moved 5 px");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.cell[0].right -= 10; }); }, "a button 10 px narrower");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.cell[1].left = d.row.cell[0].right - 20; }); }, "two buttons overlapping");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.cell[1].right = d.row.cell[1].left; }); }, "the primary hidden");
    require_refused([&] { return shifted([](ui::Dialog& d) { std::swap(d.row.cell[0], d.row.cell[1]); }); }, "two buttons swapped");
    require_refused([&] { return shifted([&](ui::Dialog& d) { d.row.cell[1].right = size.width + 5; }); }, "a button past the canvas");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.cell[0].bottom += 3; }); }, "a button of another height");
    require_refused([&] { return shifted([](ui::Dialog& d) { d.row.count = 0; }); }, "no buttons");
    const auto table = ui::table(size, {140, 405, 30, ui::token::table_cap, {2, 0, 0}});
    require(ui::problem(table, size).empty(), "the unmutated table must pass");
    const auto edited = [&](auto edit) { auto t = table; edit(t); return std::string(ui::problem(t, size)); };
    require_refused([&] { return edited([](ui::Table& t) { t.panel.left += 5; t.panel.right += 5; t.footer.left += 5; t.footer.right += 5; }); }, "table moved 5 px");
    require_refused([&] { return edited([](ui::Table& t) { t.panel.left = t.area.left; t.panel.right = t.area.right; t.footer.left = t.area.left; t.footer.right = t.area.right; }); }, "table not capped");
    require_refused([&] { return edited([](ui::Table& t) { t.footer.top -= 20; t.footer.bottom -= 20; }); }, "footer above the bottom band");
    require_refused([&] { return edited([](ui::Table& t) { t.panel.bottom = t.footer.top - 2; }); }, "panel touching the footer");
    require_refused([&] { return edited([](ui::Table& t) { t.footer.left -= 20; }); }, "table footer wider than the panel");
    require_refused([&] { return edited([](ui::Table& t) { t.row.cell[0].right -= 10; }); }, "a table button 10 px narrower");
    require(!ui::table({800, 520}, {140, 405, 19, ui::token::table_cap, {2, 0, 0}}).fits, "a canvas too short for the table must not fit");
    const auto form = ui::form({.area = {110, 30, size.width - 20, size.height - 30}, .cap = 760, .height = 19 * 28 + 165,
                                .toolbar_leading = 390, .footer = {2, 0, 0}});
    require(ui::problem(form, size).empty(), "the unmutated form must pass");
    const auto reshaped = [&](auto edit) { auto f = form; edit(f); return std::string(ui::problem(f, size)); };
    require_refused([&] { return reshaped([](ui::Form& f) { f.panel.left += 5; f.panel.right += 5; }); }, "form moved 5 px");
    require_refused([&] { return reshaped([](ui::Form& f) { f.panel.top -= 5; f.panel.bottom -= 5; }); }, "form moved up 5 px");
    require_refused([&] { return reshaped([](ui::Form& f) { f.panel.left = f.area.left; f.panel.right = f.area.right; }); }, "form not capped");
    require_refused([&] { return reshaped([](ui::Form& f) { f.footer.top -= 15; f.footer.bottom -= 15; }); }, "footer off the panel's corner");
    require_refused([&] { return reshaped([](ui::Form& f) { f.body.bottom = f.footer.top - 2; }); }, "body touching the footer");
    require_refused([&] { return reshaped([](ui::Form& f) { f.fields.left = f.body.left - 4; }); }, "fields outside the body");
    require_refused([&] { return reshaped([](ui::Form& f) { f.title.bottom = f.body.top + 10; }); }, "title over the body");
    require_refused([&] { return reshaped([](ui::Form& f) { f.body.right = f.panel.right + 5; }); }, "body outside the panel");
    require_refused([&] { return reshaped([](ui::Form& f) { f.row.cell[0].right -= 10; }); }, "a form button 10 px narrower");
    require_refused([&] { return reshaped([](ui::Form& f) { f.fits = false; }); }, "form flagged as not fitting");
    require(!ui::form({.area = {110, 30, 790, 200}, .cap = 760, .height = 600, .footer = {2, 0, 0}}).fits, "a form with no room for its fields must not fit");
    for (const ScreenRect area : {ScreenRect{110, 125, size.width - 20, size.height - 100}, ScreenRect{110, 125, 1100, size.height - 100}}) {
        const auto split = ui::split(area);
        require(ui::problem(split, size).empty(), "the unmutated split must pass");
        const auto moved = [&](auto edit) { auto p = split; edit(p); return std::string(ui::problem(p, size)); };
        require_refused([&] { return moved([](ui::Split& p) { p.list.right = p.pane.left + 5; }); }, "list over the pane");
        require_refused([&] { return moved([](ui::Split& p) { p.heading.top = p.toolbar.bottom - 3; }); }, "heading over the toolbar");
        require_refused([&] { return moved([](ui::Split& p) { p.body.right = p.pane.right + 5; }); }, "body outside the pane");
        require_refused([&] { return moved([&](ui::Split& p) { p.area.right = size.width; p.pane.right = size.width; }); }, "split at the canvas edge");
        require_refused([&] { return moved([](ui::Split& p) { p.side_by_side ? void(p.list.bottom -= 30) : void(p.list.right -= 30); }); }, "list short of the area");
        require_refused([&] { return moved([](ui::Split& p) { p.fits = false; }); }, "split flagged as not fitting");
    }
    require(!ui::split({110, 125, 790, 480}).fits, "a split with no room for its body must not fit");
    {
        const auto good = ui::grid({110, 145, 1260, 820}, {.rows = 5, .columns = 2, .row_gap = 8, .column_gap = 10, .row_min = 44, .row_max = 66,
                                                          .column_min = 100, .cap = 1120, .center_vertically = true});
        require(ui::problem(good, size).empty(), "the unmutated grid must pass");
        const auto changed = [&](auto edit) { auto g = good; edit(g); return std::string(ui::problem(g, size)); };
        require_refused([&] { return changed([](ui::CellGrid& g) { g.column[1].left += 5; }); }, "a column 5 px narrower");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.column[0].right += 20; }); }, "two columns overlapping");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.row[2].top += 3; }); }, "a row lower than the others");
        require_refused([&] { return changed([](ui::CellGrid& g) { std::swap(g.row[0], g.row[1]); }); }, "two rows swapped");
        require_refused([&] { return changed([](ui::CellGrid& g) { for (auto& c : g.column) { c.left += 7; c.right += 7; } g.block.left += 7; g.block.right += 7; }); }, "grid off centre");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.block.left = g.area.left; g.block.right = g.area.right; }); }, "grid not capped");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.row[4].bottom = g.block.bottom - 6; }); }, "cells short of the grid");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.row[1].right -= 40; }); }, "a row not across the grid");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.rows = 0; }); }, "no rows");
        require_refused([&] { return changed([](ui::CellGrid& g) { g.fits = false; }); }, "grid flagged as not fitting");
        require(!ui::grid({110, 145, 780, 400}, {.rows = 7, .columns = 2, .row_gap = 8, .row_min = 44, .row_max = 66}).fits, "seven rows in 255 px must not fit");
        require(!ui::grid({110, 145, 500, 400}, {.rows = 1, .columns = 25, .column_min = 24}).fits, "25 columns in 390 px must not fit");
    }
    {
        const auto bar = ui::tabs(ui::upper_tab_bar(110, 1070), {5, 60});
        require(ui::problem_tabs(bar, size).empty(), "the unmutated tab bar must pass");
        const auto bent = [&](auto edit) { auto g = bar; edit(g); return std::string(ui::problem_tabs(g, size)); };
        require_refused([&] { return bent([](ui::CellGrid& g) { g.block.bottom -= 5; g.row[0].bottom -= 5; for (auto& c : g.column) c.bottom -= 5; }); }, "a tab bar 30 high");
        require_refused([&] { return bent([](ui::CellGrid& g) { g.column[2].right -= 30; }); }, "a tab narrower than the others");
        require_refused([&] { return bent([](ui::CellGrid& g) { g.rows = 2; }); }, "tabs in two rows");
        require_refused([&] { return bent([&](ui::CellGrid& g) { g.block.right = size.width + 20; }); }, "a tab bar past the canvas");
        require(!ui::tabs(ui::upper_tab_bar(110, 780), {12, 60}).fits, "twelve tabs of 60 in 670 px must not fit");
    }
    {
        ui::DetailsSpec spec{.area = {110, 160, 1260, 845}, .count = 2};
        spec.rows = {12, 7}; spec.gap = {0, 5};
        const auto good = ui::details(spec);
        require(ui::problem(good, size).empty() && good.pitch == 32, "the unmutated profile page must pass");
        const auto bent = [&](auto edit) { auto d = good; edit(d); return std::string(ui::problem(d, size)); };
        require_refused([&] { return bent([](ui::Details& d) { d.table[1].top -= 10; }); }, "a table over the one above");
        require_refused([&] { return bent([](ui::Details& d) { d.table[0].bottom += 7; }); }, "a table off the row pitch");
        require_refused([&] { return bent([](ui::Details& d) { d.table[1].right -= 40; }); }, "a table short of the panel");
        require_refused([&] { return bent([](ui::Details& d) { d.line.top = d.table[1].bottom - 10; }); }, "the line over the tables");
        require_refused([&] { return bent([](ui::Details& d) { d.pitch = 40; }); }, "rows taller than the cap");
        require_refused([&] { return bent([](ui::Details& d) { d.panel.left -= 30; d.panel.right += 30; for (auto& t : d.table) { t.left -= 30; t.right += 30; } }); }, "panel off centre");
        require_refused([&] { return bent([](ui::Details& d) { d.row.trailing.top = d.line.bottom - 5; }); }, "buttons over the line");
        ui::DetailsSpec cramped{.area = {110, 160, 780, 300}, .count = 1, .reserve = 400};
        cramped.rows[0] = 10;
        require(!ui::details(cramped).fits, "a page with no room for a row must not fit");
    }
    // map: the identity, a doubling and the nearest pixel.
    require(ui::map({120, 130, 140, 150}, {100, 100, 200, 200}, {100, 100, 200, 200}) == ScreenRect{120, 130, 140, 150} &&
            ui::map({150, 150, 200, 200}, {100, 100, 200, 200}, {0, 0, 200, 200}) == ScreenRect{100, 100, 200, 200} &&
            ui::map({101, 100, 101, 100}, {100, 100, 103, 103}, {0, 0, 2, 2}) == ScreenRect{1, 0, 1, 0}, "map");
    // A canvas too short for the dialog and its footer is a decline, not a clipped dialog.
    const auto short_canvas = ui::dialog({800, 580}, {145, 390, ui::token::dialog_cap, {2, 0, 0}});
    require(!short_canvas.fits && !ui::problem(short_canvas, {800, 580}).empty(), "a canvas too short must not fit");
}

void time_and_allocations() {
    const GuiCanvas size{2000, 1500};
    // Warm the pool, then count.
    for (int i = 0; i < 4; ++i) (void)ui::dialog(size, {145, 390, 800, {3, 0, 0}});
    std::vector<double> micros;
    micros.reserve(1000);
    const auto before = allocations;
    for (int i = 0; i < 1000; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        const auto d = ui::dialog(size, {145, 390, 800, {3, 0, 0}});
        micros.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count());
        require(d.fits, "dialog fits for the timing");
    }
    // The pool owns the config and the nodes; what remains is Yoga's own flex-line vectors, one or two per solve.
    const auto per_call = double(allocations - before) / 1000;
    require(per_call <= 2.0, "a steady-state dialog allocates " + std::to_string(per_call) + " times per call (more than Yoga's own flex line)");
    std::sort(micros.begin(), micros.end());
    std::cout << "dialog geometry at 2000x1500: median " << micros[micros.size() / 2] << " us, worst " << micros.back() << " us, " << per_call << " allocations per call (Yoga's flex lines)" << std::endl;
    require(micros[micros.size() / 2] <= 200, "dialog geometry is more than four times its 50 us budget");
    std::vector<unsigned> groups{6, 5, 4, 7, 3, 9};
    micros.clear();
    for (int i = 0; i < 200; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        (void)debug_options_layout({3200, 1800}, groups);
        micros.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count());
    }
    std::sort(micros.begin(), micros.end());
    std::cout << "God Mode geometry at 3200x1800: median " << micros[micros.size() / 2] << " us" << std::endl;
    require(micros[micros.size() / 2] <= 200, "God Mode geometry is more than four times its 50 us budget");
}
}

int main() {
    try {
        solver_matches_fresh();
        sweep();
        squad_geometry();
        mutants();
        time_and_allocations();
        std::cout << "ui kit: dialog, table, form, split, grid, tabs, details and button row at " << canvases().size() << " canvases, mutants refused, footers shared" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ui kit check failed: " << e.what() << std::endl;
        return 1;
    }
}

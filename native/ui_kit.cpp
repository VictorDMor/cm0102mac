#include "ui_kit.hpp"
#include <yoga/Yoga.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace cm::aot::ui {
namespace {
// One Yoga config and a growing pool of nodes per thread. A solve detaches the children, restyles the nodes it needs
// and runs the layout, so after the pool has reached the longest track list a solve allocates nothing.
struct Pool {
    YGConfigRef config = YGConfigNew();
    YGNodeRef root = nullptr;
    std::vector<YGNodeRef> nodes;
    Pool() {
        YGConfigSetPointScaleFactor(config, 1);
        root = YGNodeNewWithConfig(config);
        nodes.reserve(32);
    }
    ~Pool() {
        YGNodeRemoveAllChildren(root);
        for (const auto node : nodes) YGNodeFree(node);
        YGNodeFree(root);
        YGConfigFree(config);
    }
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;
    YGNodeRef child(std::size_t index) {
        while (nodes.size() <= index) nodes.push_back(YGNodeNewWithConfig(config));
        return nodes[index];
    }
};
Pool& pool() {
    thread_local Pool instance;
    return instance;
}
}

std::size_t solve(ScreenRect available, std::span<const FormTrack> tracks, bool horizontal, std::span<ScreenRect> out) {
    auto& p = pool();
    // Child by child, last first: YGNodeRemoveAllChildren would shrink the children vector and allocate it again.
    for (auto count = YGNodeGetChildCount(p.root); count-- > 0;) YGNodeRemoveChild(p.root, YGNodeGetChild(p.root, count));
    YGNodeStyleSetWidth(p.root, float(available.width()));
    YGNodeStyleSetHeight(p.root, float(available.height()));
    YGNodeStyleSetFlexDirection(p.root, horizontal ? YGFlexDirectionRow : YGFlexDirectionColumn);
    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const auto node = p.child(i);
        const auto& track = tracks[i];
        YGNodeStyleSetFlexBasis(node, float(track.minimum));
        YGNodeStyleSetFlexGrow(node, track.grow);
        // Both axes every time: the node's other axis keeps what an earlier solve in the other direction gave it.
        YGNodeStyleSetMinWidth(node, horizontal ? float(track.minimum) : YGUndefined);
        YGNodeStyleSetMaxWidth(node, horizontal && track.maximum ? float(track.maximum) : YGUndefined);
        YGNodeStyleSetMinHeight(node, horizontal ? YGUndefined : float(track.minimum));
        YGNodeStyleSetMaxHeight(node, !horizontal && track.maximum ? float(track.maximum) : YGUndefined);
        YGNodeInsertChild(p.root, node, YGNodeGetChildCount(p.root));
    }
    YGNodeCalculateLayout(p.root, float(available.width()), float(available.height()), YGDirectionLTR);
    for (std::size_t i = 0; i < tracks.size() && i < out.size(); ++i) {
        const auto node = YGNodeGetChild(p.root, i);
        const int x = available.left + int(std::lround(YGNodeLayoutGetLeft(node)));
        const int y = available.top + int(std::lround(YGNodeLayoutGetTop(node)));
        out[i] = {x, y, x + int(std::lround(YGNodeLayoutGetWidth(node))), y + int(std::lround(YGNodeLayoutGetHeight(node)))};
    }
    return tracks.size();
}

int button_width(int text_px) {
    return std::clamp(text_px + 2 * token::button_pad, token::button_min, token::button_max);
}

ButtonRow buttons(ScreenRect band, ButtonSpec spec) {
    ButtonRow row;
    row.count = std::min(spec.count, max_buttons);
    row.leading = std::min(spec.leading, row.count);
    row.band = band;
    const unsigned trailing = row.count - row.leading;
    // The cells are as wide as their text asks; a band too narrow takes them down to the floor, no further.
    int width = button_width(spec.text_px);
    const int gaps = row.leading ? int(row.leading) * token::gap : 0;   // each leading cell, and the gap after the cluster
    const int needed = int(row.count) * width + gaps;
    if (needed > band.width()) width = (band.width() - gaps) / std::max(1, int(row.count));
    row.width = std::max(width, 0);
    row.fits = row.count && row.width >= token::button_floor;
    // Top to bottom the row is one token tall, at the band's bottom edge.
    const int bottom = band.bottom, top = bottom - token::button_height;
    // Leading cells flush left, one gap apart; the trailing cells flush right.
    int x = band.left;
    for (unsigned i = 0; i < row.leading; ++i) {
        row.cell[i] = {x, top, x + row.width, bottom};
        x += row.width + token::gap;
    }
    const int group = int(trailing) * row.width;
    x = band.right - group;
    row.trailing = {x, top, band.right, bottom};
    for (unsigned i = row.leading; i < row.count; ++i) {
        row.cell[i] = {x, top, x + row.width, bottom};
        x += row.width;
    }
    return row;
}

std::string_view problem(const ButtonRow& row) {
    if (row.count < 1 || row.count > max_buttons) return "button count";
    if (!row.fits) return "buttons do not fit";
    for (unsigned i = 0; i < row.count; ++i) {
        const auto& cell = row.cell[i];
        if (cell.width() < token::button_floor) return "button too narrow";
        if (std::abs(cell.width() - row.cell[0].width()) > 1) return "buttons unequal";
        if (cell.top != row.cell[0].top || cell.bottom != row.cell[0].bottom) return "buttons not on one line";
        if (cell.height() != token::button_height) return "button height";
        if (cell.left < row.band.left || cell.right > row.band.right) return "button outside the band";
        if (i && row.cell[i - 1].right > cell.left) return "buttons overlap or out of order";
    }
    if (row.count > row.leading && row.cell[row.count - 1].right != row.band.right) return "trailing group not flush right";
    return {};
}

Dialog dialog(GuiCanvas canvas, DialogSpec spec) {
    Dialog out;
    out.cap = spec.cap;
    const int right = canvas.width - token::content_right;
    // The panel and its footer must fit under `top` and above the bottom inset.
    out.area = {token::content_left, spec.top, right, canvas.height - token::inset - token::button_height - token::section};
    const int width = std::min(spec.cap, out.area.width());
    const std::array<FormTrack, 3> across{{{0, 1}, {width}, {0, 1}}};
    const auto sides = track_array({out.area.left, spec.top, out.area.right, spec.top + spec.height}, across, true);
    out.panel = {sides[1].left, spec.top, sides[1].right, spec.top + spec.height};
    out.footer = {out.panel.left, out.panel.bottom + token::section, out.panel.right,
                  out.panel.bottom + token::section + token::button_height};
    out.row = buttons(out.footer, spec.footer);
    out.fits = width > 0 && out.panel.bottom <= out.area.bottom && out.footer.bottom <= canvas.height - token::inset &&
               out.row.fits;
    return out;
}

Table table(GuiCanvas canvas, TableSpec spec) {
    Table out;
    out.cap = spec.cap;
    const int right = canvas.width - token::content_right;
    const int footer_top = canvas.height - token::inset - token::button_height;
    out.area = {token::content_left, spec.top, right, footer_top - token::section};
    const int width = std::min(spec.cap, out.area.width());
    const std::array<FormTrack, 3> across{{{0, 1}, {width}, {0, 1}}};
    const auto sides = track_array({out.area.left, spec.top, out.area.right, out.area.bottom}, across, true);
    // At least the builder's height, then as tall as the rows can use, no taller than the area.
    const int wanted = int(spec.rows) * token::row_game + 16;
    const int height = std::max(spec.min_height, std::min(wanted, out.area.height()));
    out.panel = {sides[1].left, spec.top, sides[1].right, spec.top + height};
    out.footer = {out.panel.left, footer_top, out.panel.right, footer_top + token::button_height};
    out.row = buttons(out.footer, spec.footer);
    out.fits = width > 0 && out.panel.bottom <= out.area.bottom && out.row.fits;
    return out;
}

std::string_view problem(const Table& t, GuiCanvas canvas) {
    if (!t.fits) return "table does not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(t.panel, canvas_box) || !inside(t.footer, canvas_box)) return "table outside the canvas";
    if (t.panel.width() > t.cap) return "panel wider than its cap";
    if (t.footer.top < t.panel.bottom + token::section) return "footer touches the panel";
    if (t.footer.bottom != canvas.height - token::inset) return "footer not in the bottom band";
    if (t.footer.left != t.panel.left || t.footer.right != t.panel.right) return "footer not under the panel";
    if (t.panel.left < token::content_left) return "panel over the career menu";
    if (std::abs((t.panel.left - t.area.left) - (t.area.right - t.panel.right)) > 1) return "panel not centered";
    if (const auto reason = problem(t.row); !reason.empty()) return reason;
    return {};
}

Form form(FormSpec spec) {
    Form out;
    out.area = spec.area;
    out.cap = spec.cap;
    // Centered both ways in the area, as wide as the cap allows and as tall as the rows ask.
    const int width = std::min(spec.cap, spec.area.width()), height = std::min(spec.height, spec.area.height());
    const int left = spec.area.left + (spec.area.width() - width) / 2, top = spec.area.top + (spec.area.height() - height) / 2;
    out.panel = {left, top, left + width, top + height};
    // Top to bottom: margin, title, gap, toolbar and gap (when there is one), the body, section, buttons, margin.
    const int toolbar = spec.toolbar > 0 ? spec.toolbar + token::section : 0;
    const std::array<FormTrack, 7> down{{{token::margin}, {token::title}, {token::section}, {toolbar}, {0, 1},
                                         {token::section}, {token::button_height + token::margin}}};
    const auto bands = track_array(out.panel, down, false);
    out.title = {out.panel.left + token::margin, bands[1].top, out.panel.right - token::margin, bands[1].bottom};
    if (spec.toolbar > 0) {
        const int y = bands[3].top;
        out.toolbar_leading = {out.panel.left + form_body_inset, y, out.panel.left + form_body_inset + spec.toolbar_leading, y + spec.toolbar};  // aligned with the body
        out.toolbar_trailing = {out.panel.right - token::margin - spec.toolbar_trailing, y, out.panel.right - token::margin, y + spec.toolbar};
    }
    out.body = {out.panel.left + form_body_inset, bands[4].top, out.panel.right - form_body_inset, bands[4].bottom};
    out.fields = {out.body.left + form_field_inset, out.body.top + form_field_inset, out.body.right - form_field_inset,
                  out.body.bottom - form_field_inset};
    out.footer = {out.panel.left + token::margin, bands[6].top, out.panel.right - token::margin, bands[6].bottom - token::margin};
    out.row = buttons(out.footer, spec.footer);
    out.fits = width > 0 && out.body.height() >= spec.min_body && out.fields.width() > 0 && out.row.fits &&
               (spec.toolbar <= 0 || out.toolbar_leading.right <= out.toolbar_trailing.left);
    return out;
}

std::string_view problem(const Form& f, GuiCanvas canvas) {
    if (!f.fits) return "form does not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(f.panel, canvas_box)) return "form outside the canvas";
    if (!inside(f.panel, f.area)) return "form outside its area";
    if (f.panel.width() > f.cap) return "panel wider than its cap";
    if (std::abs((f.panel.left - f.area.left) - (f.area.right - f.panel.right)) > 1) return "panel not centered";
    if (std::abs((f.panel.top - f.area.top) - (f.area.bottom - f.panel.bottom)) > 1) return "panel not centered vertically";
    for (const auto& part : {f.title, f.body, f.footer})
        if (!inside(part, f.panel)) return "part outside the panel";
    if (!inside(f.fields, f.body)) return "fields outside the body";
    if (f.title.bottom > f.body.top || (f.toolbar_leading.height() && f.toolbar_leading.bottom > f.body.top)) return "title or toolbar over the body";
    if (f.footer.top < f.body.bottom + token::section) return "footer touches the body";
    if (f.footer.bottom != f.panel.bottom - token::margin || f.footer.right != f.panel.right - token::margin) return "footer not at the panel's corner";
    if (const auto reason = problem(f.row); !reason.empty()) return reason;
    return {};
}

Split split(ScreenRect area, SplitSpec spec) {
    Split out;
    out.area = area;
    out.side_by_side = area.width() >= spec.side_by_side_from;
    if (out.side_by_side) {
        const int width = std::clamp(area.width() * spec.list_share / 100, spec.list_width_min, spec.list_width_max);
        out.list = {area.left, area.top, area.left + width, area.bottom};
        out.pane = {out.list.right + token::section, area.top, area.right, area.bottom};
    } else {
        // The pane's minimum is its bands', so the list and the body share extra height 1:2 as the bands would.
        const int pane_min = spec.toolbar + spec.gap + spec.heading + spec.gap + spec.body_min;
        const std::array<FormTrack, 3> down{{{spec.list_min, 1, spec.list_max}, {spec.gap}, {pane_min, 2}}};
        const auto bands = track_array(area, down, false);
        out.list = bands[0];
        out.pane = {area.left, bands[2].top, area.right, area.bottom};
    }
    const std::array<FormTrack, 5> pane{{{spec.toolbar}, {spec.gap}, {spec.heading}, {spec.gap}, {spec.body_min, 1}}};
    const auto bands = track_array(out.pane, pane, false);
    out.toolbar = bands[0];
    out.heading = bands[2];
    out.body = bands[4];
    out.fits = out.list.width() > 0 && out.pane.width() > 0 && out.list.height() >= spec.list_min &&
               out.body.height() >= spec.body_min && out.body.bottom <= area.bottom;
    return out;
}

std::string_view problem(const Split& p, GuiCanvas canvas) {
    if (!p.fits) return "split does not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(p.area, canvas_box)) return "split outside the canvas";
    if (!inside(p.list, p.area) || !inside(p.pane, p.area)) return "list or pane outside the area";
    for (const auto& part : {p.toolbar, p.heading, p.body})
        if (!inside(part, p.pane)) return "part outside the pane";
    if (p.toolbar.bottom > p.heading.top || p.heading.bottom > p.body.top) return "pane bands overlap";
    if (p.side_by_side) {
        if (p.list.right + token::section > p.pane.left) return "list touches the pane";
        if (p.list.top != p.area.top || p.list.bottom != p.area.bottom || p.pane.right != p.area.right) return "panes do not fill the area";
    } else {
        if (p.list.bottom > p.pane.top) return "list over the pane";
        if (p.list.width() != p.area.width() || p.pane.width() != p.area.width()) return "stacked panes not full width";
    }
    return {};
}

namespace {
// `count` equal spans of [start, start + length) with `gap` between them, the first ones a pixel longer when it does not divide.
template <class Make>
void equal_spans(int start, int length, unsigned count, int gap, Make make) {
    const int room = length - int(count - 1) * gap;
    const int each = room / int(count), extra = room % int(count);
    for (unsigned i = 0, at = 0; i < count; ++i) {
        const int size = each + (int(i) < extra ? 1 : 0);
        make(i, start + int(at), start + int(at) + size);
        at += unsigned(size + gap);
    }
}
}

CellGrid grid(ScreenRect area, GridSpec spec) {
    CellGrid out;
    out.area = area;
    out.rows = spec.rows;
    out.columns = spec.columns;
    out.row_min = spec.row_min;
    out.column_min = spec.column_min;
    out.cap = spec.cap;
    if (!spec.rows || !spec.columns || spec.rows > grid_max || spec.columns > grid_max) return out;
    const int width = spec.cap ? std::min(spec.cap, area.width()) : area.width();
    const int gaps_down = int(spec.rows - 1) * spec.row_gap;
    const int height = spec.row_max ? std::min(area.height(), int(spec.rows) * spec.row_max + gaps_down) : area.height();
    const int left = area.left + (area.width() - width) / 2;
    const int top = area.top + (spec.center_vertically ? (area.height() - height) / 2 : 0);
    out.block = {left, top, left + width, top + height};
    equal_spans(top, height, spec.rows, spec.row_gap, [&](unsigned i, int from, int to) { out.row[i] = {out.block.left, from, out.block.right, to}; });
    equal_spans(left, width, spec.columns, spec.column_gap, [&](unsigned i, int from, int to) { out.column[i] = {from, out.block.top, to, out.block.bottom}; });
    out.fits = width > 0 && out.row[spec.rows - 1].height() >= std::max(1, spec.row_min) &&
               out.column[spec.columns - 1].width() >= std::max(1, spec.column_min);
    return out;
}

std::string_view problem(const CellGrid& g, GuiCanvas canvas) {
    if (!g.rows || !g.columns || g.rows > grid_max || g.columns > grid_max) return "grid count";
    if (!g.fits) return "grid does not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(g.block, g.area) || !inside(g.block, canvas_box)) return "grid outside its area";
    if (g.cap && g.block.width() > g.cap) return "grid wider than its cap";
    if (std::abs((g.block.left - g.area.left) - (g.area.right - g.block.right)) > 1) return "grid not centered";
    const auto check = [](const auto& spans, unsigned count, bool across, int minimum, int start, int end) -> std::string_view {
        const auto low = [&](const ScreenRect& r) { return across ? r.left : r.top; };
        const auto high = [&](const ScreenRect& r) { return across ? r.right : r.bottom; };
        if (low(spans[0]) != start || high(spans[count - 1]) != end) return "cells do not fill the grid";
        for (unsigned i = 0; i < count; ++i) {
            const int size = high(spans[i]) - low(spans[i]);
            if (size < std::max(1, minimum)) return "cell too small";
            if (std::abs(size - (high(spans[0]) - low(spans[0]))) > 1) return "cells unequal";
            if (i && high(spans[i - 1]) > low(spans[i])) return "cells overlap or out of order";
            if (i && low(spans[i]) - high(spans[i - 1]) != low(spans[1]) - high(spans[0])) return "gaps unequal";
        }
        return {};
    };
    if (const auto r = check(g.column, g.columns, true, g.column_min, g.block.left, g.block.right); !r.empty()) return r;
    if (const auto r = check(g.row, g.rows, false, g.row_min, g.block.top, g.block.bottom); !r.empty()) return r;
    for (unsigned i = 0; i < g.rows; ++i)
        if (g.row[i].left != g.block.left || g.row[i].right != g.block.right) return "row not across the grid";
    for (unsigned i = 0; i < g.columns; ++i)
        if (g.column[i].top != g.block.top || g.column[i].bottom != g.block.bottom) return "column not down the grid";
    return {};
}

CellGrid tabs(ScreenRect bar, TabSpec spec) {
    return grid(bar, {.rows = 1, .columns = spec.count, .row_min = token::tab_height, .column_min = spec.min_width});
}

std::string_view problem_tabs(const CellGrid& g, GuiCanvas canvas) {
    if (g.rows != 1) return "tabs not one row";
    if (g.block.height() != token::tab_height) return "tab bar height";
    if (g.block.left < 0 || g.block.right > canvas.width || g.block.bottom > canvas.height) return "tab bar outside the canvas";
    return problem(g, canvas);
}

Details details(DetailsSpec spec) {
    Details out;
    out.area = spec.area;
    out.cap = spec.cap;
    out.max_pitch = spec.max_pitch;
    out.count = std::min(spec.count, details_max);
    if (!out.count) return out;
    const int width = std::min(spec.cap, spec.area.width());
    const int left = spec.area.left + (spec.area.width() - width) / 2;
    int rows = 0, gaps = 0;
    for (unsigned i = 0; i < out.count; ++i) {
        rows += spec.rows[i];
        if (i) gaps += spec.gap[i];
        if (spec.rows[i] < 1 || spec.rows[i] > 30 || (i && spec.gap[i] < 0)) return out;
    }
    out.pitch = std::min(spec.max_pitch, (spec.area.bottom - spec.reserve - gaps - spec.area.top) / rows);
    int top = spec.area.top;
    for (unsigned i = 0; i < out.count; ++i) {
        if (i) top += spec.gap[i];
        out.table[i] = {left, top, left + width, top + spec.rows[i] * out.pitch};
        top = out.table[i].bottom;
    }
    out.line = {left, top + spec.line_gap, left + width, top + spec.line_gap + spec.line};
    const int band = out.line.bottom + spec.footer_gap;
    out.row = buttons({left, band, left + width, band + token::button_height}, {std::max(1u, std::min(spec.buttons, max_buttons)), 0, 0});
    out.panel = {left, spec.area.top, left + width, out.line.bottom};
    out.fits = width > 0 && out.pitch >= 1 && out.row.fits;
    return out;
}

std::string_view problem(const Details& d, GuiCanvas canvas) {
    if (!d.count || d.count > details_max) return "details count";
    if (!d.fits) return "details do not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(d.panel, canvas_box) || !inside(d.row.trailing, canvas_box)) return "details outside the canvas";
    if (d.panel.width() > d.cap) return "panel wider than its cap";
    if (d.panel.left < token::content_left) return "panel over the career menu";
    if (std::abs((d.panel.left - d.area.left) - (d.area.right - d.panel.right)) > 1) return "panel not centered";
    if (d.pitch < 1 || d.pitch > d.max_pitch) return "row pitch";
    for (unsigned i = 0; i < d.count; ++i) {
        const auto& t = d.table[i];
        if (t.left != d.panel.left || t.right != d.panel.right) return "table not across the panel";
        if (t.height() < d.pitch || t.height() % d.pitch) return "table not at the row pitch";
        if (i ? t.top < d.table[i - 1].bottom : t.top != d.panel.top) return "tables overlap or out of order";
    }
    if (d.line.left != d.panel.left || d.line.right != d.panel.right || d.line.top < d.table[d.count - 1].bottom) return "line not under the tables";
    if (d.row.trailing.top < d.line.bottom) return "buttons over the line";
    if (d.row.trailing.right != d.panel.right) return "buttons not at the panel's right";
    if (const auto reason = problem(d.row); !reason.empty()) return reason;
    return {};
}

ScreenRect map(ScreenRect box, ScreenRect from, ScreenRect to) {
    const auto along = [](int value, int origin, int length, int start, int extent) {
        if (length <= 0) return start;
        const long long offset = (long long)(value - origin) * extent;
        return start + int((offset >= 0 ? offset + length / 2 : offset - length / 2) / length);
    };
    return {along(box.left, from.left, from.width(), to.left, to.width()), along(box.top, from.top, from.height(), to.top, to.height()),
            along(box.right, from.left, from.width(), to.left, to.width()), along(box.bottom, from.top, from.height(), to.top, to.height())};
}

std::string_view problem(const Dialog& d, GuiCanvas canvas) {
    if (!d.fits) return "dialog does not fit";
    const ScreenRect canvas_box{token::inset, token::inset, canvas.width - token::inset, canvas.height - token::inset};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    if (!inside(d.panel, canvas_box) || !inside(d.footer, canvas_box)) return "dialog outside the canvas";
    if (d.panel.width() > d.cap) return "panel wider than its cap";
    if (d.footer.top < d.panel.bottom + token::section) return "footer touches the panel";
    if (d.footer.left != d.panel.left || d.footer.right != d.panel.right) return "footer not under the panel";
    if (d.panel.left < token::content_left) return "panel over the career menu";
    // Centered in the content area, to a pixel.
    if (std::abs((d.panel.left - d.area.left) - (d.area.right - d.panel.right)) > 1) return "panel not centered";
    if (const auto reason = problem(d.row); !reason.empty()) return reason;
    return {};
}
}

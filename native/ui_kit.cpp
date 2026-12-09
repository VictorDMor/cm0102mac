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

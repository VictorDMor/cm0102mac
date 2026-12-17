#include "club_squad_layout.hpp"

namespace cm::aot::ui::squad {
namespace {
ScreenRect take_right(ScreenRect& space, int width, int gap) {
    const ScreenRect box{space.right - width, space.top, space.right, space.bottom};
    space.right = box.left - gap;
    return box;
}
} // namespace

Plan arrange(GuiCanvas canvas, const Spec& spec) {
    Plan plan{};
    if (canvas.original() || canvas != bounded_gui_canvas(canvas.width, canvas.height) ||
        spec.filters < position_filters || spec.filters > max_filters || spec.fields > max_fields)
        return plan;
    const auto panel = ScreenLayout{canvas}.page(1600, 125);
    for (unsigned i = 0; i < spec.filters; ++i)
        if (spec.filter_text[i] < 0 || spec.filter_text[i] > panel.width()) return plan;
    const bool compact = canvas.height < 740;
    const int gap = compact ? 4 : token::gap;
    const int height = compact ? 22 : canvas.height < 840 ? 26 : 30;
    int y = panel.top;
    const auto band = [&] { return ScreenRect{panel.left, y, panel.right, y + height}; };
    auto toolbar = band();
    int required = 0, buttons = 0;
    for (unsigned i = 0; i < max_menus; ++i) {
        if (spec.menus[i] > 2 || spec.menu_text[i] < 0 || spec.menu_text[i] > panel.width()) return plan;
        const int count = spec.menus[i];
        if (!count) continue;
        required += count * std::max(64, spec.menu_text[i]) + token::gap;
        buttons += count;
    }
    if (!buttons) return plan;
    const int title_min = std::clamp(spec.title_text, 75, 168) + 53;
    const bool shortcut = spec.shortcut_text > 0 && spec.shortcut_text <= panel.width() && panel.width() >= 860 &&
                          required + std::max(106, spec.shortcut_text + 24) + token::gap + title_min <= panel.width();
    if (shortcut) {
        required += std::max(106, spec.shortcut_text + 24) + token::gap;
        ++buttons;
    }
    const int spare = std::max(0, (panel.width() - required - title_min) / buttons);
    const int limit = std::clamp(panel.width() / 8, 108, 152);
    const auto grow = [&](int minimum) { return std::max(minimum, std::min(limit, minimum + spare)); };
    for (int i = max_menus - 1; i >= 0; --i) {
        if (spec.menus[i])
            plan.menus[i] = take_right(toolbar, grow(std::max(64, spec.menu_text[i])) * spec.menus[i], token::gap);
        if (i == 1 && shortcut)
            plan.switch_view = take_right(toolbar, grow(std::max(106, spec.shortcut_text + 24)), token::gap);
    }
    if (toolbar.width() < 45) return plan;
    plan.title = toolbar;
    plan.title.right = std::min(toolbar.right - 49, toolbar.left + std::clamp(spec.title_text, 75, panel.width()));
    if (plan.title.width() < 54) plan.title.right = plan.title.left;
    const auto count_left = plan.title.width() ? plan.title.right + token::gap : panel.left;
    plan.count = {count_left, toolbar.top, count_left + 41, toolbar.bottom};
    y += height + gap;

    // Keep the five positions together. Long translations get another
    // line for availability and reserves instead of clipped labels.
    const auto minimum = [&](unsigned begin, unsigned end) {
        int pixels = 0;
        for (unsigned i = begin; i < end; ++i) pixels += spec.filter_text[i] + 16;
        return pixels + (int(end - begin) - 1) * 4;
    };
    const int group = token::section * 2;
    const bool split = spec.filters > position_filters && minimum(0, spec.filters) + group - 4 > panel.width();
    const auto filters = [&](unsigned begin, unsigned end) {
        const int split_gap = !split && end > position_filters ? group - 4 : 0;
        const int extra = panel.width() - minimum(begin, end) - split_gap;
        if (extra < 0) return false;
        int x = panel.left;
        for (unsigned i = begin; i < end; ++i) {
            if (i == position_filters) x += split_gap;
            const int right = x + spec.filter_text[i] + 16 + extra * int(i - begin + 1) / int(end - begin) -
                              extra * int(i - begin) / int(end - begin);
            plan.filters[i] = {x, y, right, y + height};
            x = right + 4;
        }
        y += height + gap;
        return true;
    };
    if (!filters(0, split ? position_filters : spec.filters)) return plan;
    if (split && !filters(position_filters, spec.filters)) return plan;
    if (spec.lineup) {
        plan.lineup = band();
        y += height + gap;
    }
    plan.header = band();
    y += height + 1;

    const int available = canvas.height - 100 - y;
    const int row_height = compact ? 21 : canvas.height < 840 ? token::row_host : token::row_game;
    plan.rows = std::min(30, available / row_height);
    if (plan.rows < 8) return plan;
    const int bottom = y + std::min(available, int(plan.rows) * 36);
    plan.list = {panel.left, y, panel.right, bottom};
    const int gutter = spec.players > plan.rows ? 22 : 0;
    plan.header.right -= gutter;
    // In the traditional view a record has a slot, status, name and
    // criterion. Keep the name flexible and independent of the status.
    if (spec.fields) {
        if (spec.fields < 4) return plan;
        // Only the criterion selected through the menu needs an extra
        // column. The widths at their minima fit the 800px panel with
        // the scrollbar present. All remaining space goes to the name.
        constexpr FormTrack fields[]{{46, 1, 76},  {40, 1, 70},  {156, 7},     {76, 2, 182},
                                     {48, 1, 104}, {88, 2, 180}, {82, 2, 178}, {104, 2, 200}};
        solve(plan.header, std::span{fields}.first(spec.fields), true, plan.fields);
        // Several tracks can hit their caps on different passes of
        // flex layout. Give any remaining pixels to the only uncapped
        // field, so the last hit box ends exactly before the scrollbar.
        const auto unused = plan.header.right - plan.fields[spec.fields - 1].right;
        plan.fields[2].right += unused;
        for (unsigned i = 3; i < spec.fields; ++i) {
            plan.fields[i].left += unused;
            plan.fields[i].right += unused;
        }
        if (plan.fields[2].width() < 150) return plan;
    } else {
        if (!spec.detail_weight[2]) return plan;
        // Original detail views share 13 slots, some deliberately hidden.
        // Reserve the measured heading and value widths first. Share the
        // remaining space in the proportions chosen by each view.
        int minimum = 0, total = 0;
        for (unsigned col = 0; col < detail_fields; ++col) {
            const int share = spec.detail_weight[col], wanted = spec.detail_text[col];
            if (share < 0 || share > 255 || wanted < 0 || wanted > panel.width() || (!share && wanted)) return plan;
            total += share;
            minimum += wanted;
        }
        const int leftover = plan.header.width() - minimum;
        if (leftover < 0) return plan;
        int x = plan.header.left, weight = 0;
        for (unsigned col = 0; col < detail_fields; ++col) {
            const auto next = weight + spec.detail_weight[col];
            const int right = x + spec.detail_text[col] + (leftover * next / total - leftover * weight / total);
            plan.fields[col] = {x, plan.header.top, right, plan.header.bottom};
            x = right;
            weight = next;
        }
    }
    plan.fits = true;
    return plan;
}
} // namespace cm::aot::ui::squad

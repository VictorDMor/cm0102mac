#include "screen_layout.hpp"
#include "adaptive_gui.hpp"
#include "club_squad_screen.hpp"
#include "gui_guest_scope.hpp"
#include "form_layout.hpp"
#include "ui_kit_screen.hpp"
#include <array>
#include <span>

namespace cm::aot {
namespace {
struct GridAnchor { int left, right; LayoutAxis horizontal; };
struct ControlAnchor {
    ScreenRect original;
    LayoutAxis horizontal;
    bool any_top = false;
    LayoutAxis vertical = LayoutAxis::fixed;
};

// Shared table panels. Popup grids keep their original links and bounds;
// their placement is calculated when the original opens them.
constexpr GridAnchor club_grids[]{
    {100, 790, LayoutAxis::stretch},      // section tabs (across the title bar, not the page)
    {110, 332, LayoutAxis::leading},      // View / Criteria (squad)
    {110, 360, LayoutAxis::leading},      // View / season (transfers, calendar)
    {110, 780, LayoutAxis::stretch},      // roster, non-scrolling headings
    {110, 758, LayoutAxis::stretch},      // heading with 22px scrollbar gutter
};
constexpr GridAnchor squad_grids[]{
    {530, 780, LayoutAxis::trailing},     // Clear Team / Filter
    {558, 780, LayoutAxis::trailing},     // same toolbar with Lineup present
    {334, 556, LayoutAxis::centered},     // Lineup
    {334, 444, LayoutAxis::centered},     // Lineup with Debugging
    {446, 556, LayoutAxis::centered},     // Debugging
};
constexpr ControlAnchor club_controls[]{
    {{110, 0, 780, 35}, LayoutAxis::stretch, true}, // roster heading
    {{110, 0, 780, 20}, LayoutAxis::stretch, true}, // optional bottom note
    {{710, 15, 785, 35}, LayoutAxis::trailing}, // Print
    {{660, 4, 785, 24}, LayoutAxis::trailing},  // contextual club action
    {{620, 4, 785, 24}, LayoutAxis::trailing},  // Force Results
};
constexpr ControlAnchor transfer_controls[]{
    {{655, 0, 780, 20}, LayoutAxis::trailing, true}, // View menu
};
constexpr GridAnchor calendar_grids[]{
    {530, 780, LayoutAxis::trailing}, // Arrange / Cancel
};
constexpr ControlAnchor calendar_controls[]{
    {{0, 0, 799, 599}, LayoutAxis::stretch, false, LayoutAxis::stretch}, // Cancel hit area
};
constexpr GridAnchor calendar_cells[]{
    {110, 758, LayoutAxis::stretch}, // explicit full-row fixture/action hit areas
};
constexpr GridAnchor search_grids[]{
    {530, 780, LayoutAxis::trailing}, // Filter / Clear
};
constexpr ControlAnchor search_controls[]{
    {{100, 10, 790, 70}, LayoutAxis::stretch}, // search title
    {{0, 0, 799, 599}, LayoutAxis::stretch, false, LayoutAxis::stretch}, // selection dismissal
};
struct TableRecipe {
    std::span<const GridAnchor> grids;
    std::span<const ControlAnchor> controls;
    std::span<const GridAnchor> cells;
    bool search_report = false;
    bool search_shell = false;
    // The columns the page's grids follow (zero: the whole content area).
    ScreenRect panel{};
    bool only_tabs = false;
};
void apply_recipe(State& s, std::uint32_t display, const ScreenLayout& layout, TableRecipe recipe) {
    const auto panel = recipe.panel.width() > 0 ? recipe.panel : layout.content();
    // The page's own rectangles follow its panel; the title bar's controls (above the tabs) and the areas that cover the
    // whole classic canvas follow the canvas.
    const auto place = [&](ScreenRect original, LayoutAxis horizontal, LayoutAxis vertical) {
        if (original.left < 100 || original.top < 80) return layout.anchor(original, horizontal, vertical);
        // The tab bars (and a footer of the same span) run across the title bar's width, as on every tabbed page.
        if (original.left == 100 && original.right == 790) {
            const auto box = layout.anchor(original, LayoutAxis::fixed, vertical);
            return ScreenRect{layout.tabs_left(), box.top, layout.tabs_right(), box.bottom};
        }
        return layout.anchor_in(panel, original, horizontal, vertical);
    };
    GuiGuestScope preserve(s);
    guest::Cpu c(s);
    // AutoGrid writes its caller's linkage area before allocating its frame.
    // Keep those extra calls below the original caller's stack pointer too.
    c.set(1, c.sp() - 0x400);
    const auto read_rect = [&](std::uint32_t at) {
        return ScreenRect{c.i32(at), c.i32(at + 4), c.i32(at + 8), c.i32(at + 12)};
    };
    const auto write_rect = [&](std::uint32_t at, ScreenRect rect) {
        c.put32(at, rect.left); c.put32(at + 4, rect.top);
        c.put32(at + 8, rect.right); c.put32(at + 12, rect.bottom);
    };
    const auto grid_rule = [&](ScreenRect rect) -> const GridAnchor* {
        if (recipe.only_tabs && (rect.left != 100 || rect.right != 790)) return nullptr;
        for (const auto rules : {std::span<const GridAnchor>{club_grids}, recipe.grids})
            for (const auto& rule : rules) if (rect.left == rule.left && rect.right == rule.right) return &rule;
        return nullptr;
    };
    int search_description_top = -1;
    if (recipe.search_shell) {
        for (unsigned i = 0, count = std::min<unsigned>(250, c.u16(display + 0x129da4)); i < count; ++i) {
            const auto area = display + 4 + i * 0xbf0;
            if (c.i32(area) == 110 && c.i32(area + 8) == 485 && c.u8(area + 0xbb0) == 3)
                search_description_top = c.i32(area + 12) + 5;
        }
    }
    // Some calendar actions span a whole row with explicit X overrides.
    // AutoGrid recomputes their Y from the row but honors these X coordinates.
    for (unsigned i = 0, count = std::min<unsigned>(1200, c.u16(display + 0x129da6)); i < count; ++i) {
        const auto control = display + 0xba864 + i * 0x17c;
        if (c.i16(control + 0x72) < 0) continue;
        for (const auto& rule : recipe.cells) {
            if (c.i32(control + 0x28) != rule.left || c.i32(control + 0x2c) != rule.right) continue;
            const auto bounds = layout.anchor_in(panel, {rule.left,0,rule.right,0}, rule.horizontal, LayoutAxis::fixed);
            c.put32(control + 0x28, bounds.left); c.put32(control + 0x2c, bounds.right);
            break;
        }
    }
    for (unsigned i = 0, count = std::min<unsigned>(250, c.u16(display + 0x129da4)); i < count; ++i) {
        const auto area = display + 4 + i * 0xbf0;
        const auto original = read_rect(area);
        // A scout's club assignment uses a linked description grid. Its
        // right edge depends on the pager, so it has no fixed-width recipe.
        const bool description = recipe.search_shell && search_description_top >= 0 &&
            original.left == 110 && original.right <= 780 && original.top == search_description_top &&
            original.height() == 20 && c.u8(area + 0xbb0) == 1 && c.u8(area + 0xbb1) == 1;
        const auto* rule = grid_rule(original);
        if (rule || description) {
            const bool report = recipe.search_report && original.left == 110 && original.right == 780 &&
                                c.u8(area + 0xbb0) == 13;
            int report_left = 0, report_right = 0;
            if (report) {
                c.set(3, area); c.call(0x10714630, 0xfffffff0);
                report_left = c.i32(area + 0x1c + 7 * 4);
                report_right = c.i32(area + 0x10c + 7 * 4);
            }
            // Some builders emit the footer directly rather than using the
            // common footer helper. Already positioned footers stay intact.
            // At height 645 the lower search tabs have this same rectangle;
            // only the two-button footer owns a two-column, one-row grid.
            const auto vertical = recipe.search_shell && original == ScreenRect{100,555,790,590} &&
                                  c.u8(area + 0xbb0) == 2 && c.u8(area + 0xbb1) == 1
                ? LayoutAxis::trailing : LayoutAxis::fixed;
            const auto adjusted = place(original, description ? LayoutAxis::stretch : rule->horizontal, vertical);
            write_rect(area, adjusted);
            // Let the existing grid publish identical drawing/hit rectangles
            // to its child controls, preserving its data and scroll position.
            c.set(3, area); c.call(0x10714630, 0xfffffff0);
            if (report || description) {
                const int left_delta = description ? (adjusted.left + adjusted.right - original.left - original.right) / 2
                    : c.i32(area + 0x1c + 7 * 4) - report_left;
                const int right_delta = description ? left_delta : c.i32(area + 0x10c + 7 * 4) - report_right;
                for (unsigned j = 0, controls = std::min<unsigned>(1200, c.u16(display + 0x129da6)); j < controls; ++j) {
                    const auto control = display + 0xba864 + j * 0x17c;
                    if (c.i16(control + 0x72) != int(i)) continue;
                    const int left = c.i32(control + 0x28), right = c.i32(control + 0x2c);
                    if (left <= 0 || right <= 0) continue;
                    // The original report starts 5px before column seven.
                    // Its full text grows with that column; club links keep
                    // their measured widths and the same left alignment.
                    // Scout descriptions instead retain their measured text
                    // and link widths, moving together around the new center.
                    const bool base = report && !c.u32(control + 8) && left == 500 && right == 710;
                    c.put32(control + 0x28, left + left_delta);
                    c.put32(control + 0x2c, right + (base ? right_delta : left_delta));
                }
            }
            c.set({{3, area}, {4, 0}}); c.call(0x10714110, 0xfffffff0);
        }
    }
    for (unsigned i = 0, count = std::min<unsigned>(1200, c.u16(display + 0x129da6)); i < count; ++i) {
        const auto control = display + 0xba864 + i * 0x17c;
        // Grid-owned controls were already positioned above. A resized cell
        // can happen to match a legacy standalone rectangle at narrow widths.
        if (c.i16(control + 0x72) >= 0) continue;
        const auto bounds = control + 0x10;
        const auto original = read_rect(bounds);
        bool matched = false;
        for (const auto rules : {std::span<const ControlAnchor>{club_controls}, recipe.controls}) {
            for (const auto& rule : rules) if (original == rule.original ||
                (rule.any_top && original.left == rule.original.left && original.right == rule.original.right &&
                 original.height() == rule.original.height())) {
                write_rect(bounds, place(original, rule.horizontal, rule.vertical));
                matched = true; break;
            }
            if (matched) break;
        }
    }
}
// Search's standalone controls: the funds line in the title bar follows the canvas's right edge; the pager row under the
// toolbar follows the page. Then the Back/Next footer becomes the kit's row in the bottom band, right-aligned to the page.
void apply_search_controls(State& s, std::uint32_t display, const ScreenLayout& layout, ScreenRect panel) {
    guest::Cpu c(s);
    int pager_top = -1;
    for (unsigned i = 0, count = std::min<unsigned>(250, c.u16(display + 0x129da4)); i < count; ++i) {
        const auto area = display + 4 + i * 0xbf0;
        // The leading toolbar stays fixed even when the tabs wrap to a
        // second row; its bottom defines the adjacent pagination row.
        if (c.i32(area) == 110 && c.i32(area + 8) == 485 && c.u8(area + 0xbb0) == 3)
            pager_top = c.i32(area + 12) + 5;
    }
    for (unsigned i = 0, count = std::min<unsigned>(1200, c.u16(display + 0x129da6)); i < count; ++i) {
        const auto control = display + 0xba864 + i * 0x17c;
        if (c.i16(control + 0x72) >= 0) continue;
        const ScreenRect before{c.i32(control + 0x10), c.i32(control + 0x14),
                                c.i32(control + 0x18), c.i32(control + 0x1c)};
        const bool funds = before.right == 785 && before.top == 15 && before.bottom == 35;
        const bool pagination = pager_top >= 0 && before.top == pager_top && before.height() == 20 &&
                                before.left >= 110 && before.right <= 780;
        if (!funds && !pagination) continue;
        const auto horizontal = pagination && before.left == 110 ? LayoutAxis::stretch : LayoutAxis::trailing;
        const auto after = funds ? layout.anchor(before, horizontal, LayoutAxis::fixed)
                                 : layout.anchor_in(panel, before, horizontal, LayoutAxis::fixed);
        c.put32(control + 0x10, after.left); c.put32(control + 0x18, after.right);
    }
    const GuestScreen screen{c, display};
    int footer = -1;
    for (unsigned i = 0, count = ui::grid_count(screen); i < count; ++i) {
        const auto area = screen.grid(i);
        const auto box = screen.rect(area);
        if (screen.columns(area) != 2 || screen.rows(area) != 1 || box.top != layout.footer().top || box.bottom != layout.footer().bottom) continue;
        if (footer >= 0) return ui::note_decline("search", {"ambiguous", "footer"});
        footer = int(i);
    }
    if (footer < 0) return ui::note_decline("search", {"missing", "footer"});
    const auto row = ui::buttons({panel.left, layout.footer().top, panel.right, layout.footer().bottom}, {2, 0, 0});
    if (const auto reason = ui::problem(row); !reason.empty()) return ui::note_decline("search", {reason, "footer"});
    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    ui::place_row(screen, unsigned(footer), row, ui::control_count(screen));
}
// A player's profile (builder 0x10389ce0: Info and Attributes, Injuries & Bans, Contract and Status, History): the
// body table (attributes, or the section's own list) over the seven-row summary, the positions strip and the footer.
// On the kit's profile page (ui::details), as the staff profiles are: a panel centered and at most 1500 wide, the two
// tables in their order with their classic gap, every row at one pitch of at most 32, the positions strip 5 under the
// summary and the footer's buttons 10 under it, right-aligned to the panel. The title, tabs and other full-width grids
// span the panel; their rich text and links keep their widths and move with its centre; the body's value-column texts
// keep their offsets from the column AutoGrid measures. A page of another shape declines (classic geometry).
void apply_player_details(State& s, std::uint32_t display, const ScreenLayout& screen) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen guest{c, display};
    const auto decline = [](std::string_view reason, std::string_view slot) { ui::note_decline("player profile", {reason, slot}); };
    const auto history = c.u32(c.toc(-0x7bb0) + 0x10);
    const auto section = c.u32(history + 0x14 + 8);
    const bool playing_attributes = section == 1, player_history = section == 5;
    const auto history_view = c.u32(history + 0x14 + 5 * 8);
    const unsigned body_columns = !player_history ? (playing_attributes ? 6 : 2) :
        history_view == 2 ? 14 : history_view == 4 ? 4 : history_view == 16 ? 2 : 3;
    const unsigned grids = ui::grid_count(guest), controls = ui::control_count(guest);
    int body = -1, summary = -1, footer = -1;
    for (unsigned i = 0; i < grids; ++i) {
        const auto at = guest.grid(i);
        const auto box = guest.rect(at);
        if ((box == screen.footer() || box == ScreenRect{100, 555, 790, 590}) && guest.rows(at) == 1 &&
            guest.columns(at) >= 1 && guest.columns(at) <= ui::max_buttons) {
            if (footer >= 0) return decline("ambiguous", "footer");
            footer = int(i);
        }
        if (box.left != 110 || box.right != 780) continue;
        if (guest.columns(at) == body_columns) body = int(i);
        if (guest.columns(at) == 12 && guest.rows(at) == 7) summary = int(i);
    }
    if (body < 0) return decline("missing", "body");
    if (summary < 0) return decline("missing", "summary");
    if (footer < 0) return decline("missing", "footer");
    const auto body_rect = guest.rect(guest.grid(unsigned(body)));
    const auto summary_rect = guest.rect(guest.grid(unsigned(summary)));
    const int body_rows = guest.rows(guest.grid(unsigned(body)));
    if (summary_rect.top < body_rect.bottom) return decline("shape", "summary");

    // The page: the body and the summary, the positions strip under them.
    const auto content = screen.content(body_rect.top);
    ui::DetailsSpec spec{.area = {content.left, body_rect.top, content.right, content.bottom}, .count = 2,
                         .buttons = guest.columns(guest.grid(unsigned(footer)))};
    spec.rows = {body_rows, 7};
    spec.gap = {0, summary_rect.top - body_rect.bottom};
    const auto page = ui::details(spec);
    if (const auto reason = ui::problem(page, screen.canvas); !reason.empty()) return decline(reason, "details");
    const auto panel = page.panel;
    const int trail = panel.right - 780;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, guest);
    for (unsigned i = 0; i < grids; ++i) {
        if (int(i) == footer) continue;
        const auto area = guest.grid(i);
        const auto before = guest.rect(area);
        if (before == ScreenRect{110,125,360,145}) {
            // The History tab's View menu: at the panel's left edge, its classic width.
            const ScreenRect after{panel.left, before.top, panel.left + before.width(), before.bottom};
            guest.write(area, after);
            guest.measure(area);
            for (unsigned j = 0; j < controls; ++j) {
                const auto control = guest.control(j);
                if (c.i16(control + 0x72) != int(i) || c.i32(control + 0x28) <= 0) continue;
                const auto text = DetailsLayout::centered_text({c.i32(control + 0x28), 0, c.i32(control + 0x2c), 0}, before, after);
                c.put32(control + 0x28, text.left); c.put32(control + 0x2c, text.right);
            }
            guest.publish(area);
            continue;
        }
        const bool career_header = player_history && history_view == 2 &&
            guest.columns(area) == 12 && before.left == 110 && before.bottom == body_rect.top &&
            (before.right == 780 || before.right == 760);
        if (!((before.left == 100 && before.right == 790) || (before.left == 110 && before.right == 780) ||
              career_header)) continue;
        // Full-width grids span the panel (a header that stopped short of the scrollbar keeps its gutter).
        ScreenRect after{panel.left, before.top, panel.right - (career_header ? 780 - before.right : 0), before.bottom};
        if (int(i) == body) after = page.table[0];
        else if (before == summary_rect) after = page.table[1];
        int previous_value_start = 0;
        const unsigned text_column = player_history ? 2 : 1;
        if (int(i) == body && !playing_attributes && (!player_history || history_view == 1)) {
            // Details and achievement text use explicit left edges relative
            // to their value column, including its scrollbar gutter.
            guest.measure(area);
            previous_value_start = before.left + c.i32(area + 0x1c + text_column * 4);
        }
        guest.write(area, after);
        guest.measure(area);
        // The title, biography and loan message contain individually clickable
        // rich-text fragments with explicit X overrides. Keep each fragment's
        // width and move the whole group with its original alignment.
        for (unsigned j = 0; j < controls; ++j) {
            const auto control = guest.control(j);
            if (c.i16(control + 0x72) != int(i)) continue;
            auto text = ScreenRect{c.i32(control + 0x28), 0, c.i32(control + 0x2c), 0};
            if (text.left <= 0 || text.right <= 0) continue;
            if (int(i) == body && playing_attributes) {
                const auto left = after.left + c.i32(area + 0x1c + 4 * 4);
                const auto right = after.left + c.i32(area + 0x10c + 5 * 4);
                if (text.left == 558 && text.right == 780) text = {left,0,right,0};
                else text = DetailsLayout::centered_text(text, {568,0,780,0}, {left+10,0,right,0});
            } else if (int(i) == body && (!player_history || history_view == 1)) {
                const int shift = after.left + c.i32(area + 0x1c + text_column * 4) - previous_value_start;
                // Achievements retain their original wrapping and explicit
                // 22px text gutter; links keep their individual widths.
                const int text_right = player_history && text.right == before.right - 22
                    ? before.right - 22 : before.right;
                const int text_left = player_history ? before.left + (text_right - before.left) * 8 / 23 : 258;
                const bool full_value = !c.u32(control + 8) && text.left == text_left && text.right == text_right;
                text.left += shift;
                text.right = full_value ? after.right - (before.right - text_right) : text.right + shift;
            } else text = DetailsLayout::centered_text(text, before, after);
            c.put32(control + 0x28, text.left); c.put32(control + 0x2c, text.right);
        }
        guest.publish(area);
    }
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = guest.control(i);
        if (c.i16(control + 0x72) >= 0) continue;
        const auto before = guest.rect(control + 0x10);
        if (move_profile_arrow(guest, control, panel.left)) continue;
        if (before == ScreenRect{660,4,785,24})
            // The Action menu at the panel's right, as on the staff profiles.
            guest.write(control + 0x10, {panel.right - 130, 4, panel.right - 5, 24});
        else if (player_history && history_view == 1 && before.top == body_rect.top - 60 &&
                 before.height() == 20 && before.left >= 360 && before.right <= 780)
            // The original >100-event pager is three standalone controls,
            // including its counter and disabled arrows with action zero.
            guest.write(control + 0x10, {before.left + trail, before.top, before.right + trail, before.bottom});
        else if (before.left == 110 && before.right == 780 && before.top == summary_rect.bottom + 5 && before.height() == 30)
            guest.write(control + 0x10, page.line);
        else if (player_history && before.left == 110 && before.right == 780 &&
                 before.height() == 30 && before.bottom + 5 <= body_rect.top)
            guest.write(control + 0x10, {panel.left, before.top, panel.right, before.bottom});
    }
    commit.button_row(unsigned(footer), page.row, controls);
}
}
namespace {
void lay_out_built_screen(State& s, std::uint32_t display, std::uint32_t builder) {
    const ScreenLayout layout{gui_canvas(s)};
    if (layout.canvas.original() || !adaptive_screen_available(s, builder)) return;
    switch (screen_template(builder)) {
    case ScreenTemplate::startup: layout_startup(s, display, layout.canvas); break;
    // Season controls and their layout are applied together after this pass.
    case ScreenTemplate::league_selection: break;
    // God Mode's pages lay themselves out from the canvas while they build.
    case ScreenTemplate::god_mode_page: break;
    case ScreenTemplate::load_browser: layout_load_browser(s, display, layout.canvas); break;
    case ScreenTemplate::club_tables:
        switch (adaptive_club_section(s)) {
        // The squad, transfers and calendar follow the club pages' panel (1600 at most, centered), as Next Match and
        // Club Information do.
        case 1: {
            // The list publishes its own cells. Measure only the common tab bars again,
            // or use the complete previous recipe when the builder has a different shape.
            const bool squad = layout_club_squad(s, display, layout.canvas);
            apply_recipe(s, display, layout, {squad_grids, {}, {}, false, false, layout.page(1600), squad});
            break;
        }
        case 2: apply_recipe(s, display, layout, {{}, transfer_controls, {}, false, false, layout.page(1600)}); break;
        case 4: apply_recipe(s, display, layout, {calendar_grids, calendar_controls, calendar_cells, false, false, layout.page(1600)}); break;
        case 3: layout_next_match(s, display, layout.canvas); break;
        case 5: layout_club_information(s, display, layout.canvas); break;
        }
        break;
    case ScreenTemplate::player_details: {
        guest::Cpu c(s);
        const auto history = c.u32(c.toc(-0x7bb0) + 0x10);
        // A player who is also staff shows the staff Info page (with his season summary) in his staff view.
        const bool staff_info = c.u32(history + 0x14 + 8) == 1 && c.u32(history + 0x14 + 4 * 8) == 1;
        if (builder == 0x1038e350) layout_compare_players(s, display, layout.canvas);
        else if (c.u32(c.u32(history + 0x14) + 0x14) && !staff_info) apply_player_details(s, display, layout);
        else layout_staff_profile(s, display, layout.canvas);
        break;
    }
    case ScreenTemplate::search_filters: layout_search_filters(s, display, layout.canvas); break;
    case ScreenTemplate::transfer_proposal: layout_transfer_proposal(s, display, layout.canvas); break;
    case ScreenTemplate::contract_negotiation: layout_contract_negotiation(s, display, layout.canvas); break;
    case ScreenTemplate::loan_terms: layout_negotiation_dialog(s, display, layout.canvas, true); break;
    case ScreenTemplate::negotiation_confirmation: layout_negotiation_dialog(s, display, layout.canvas, false); break;
    case ScreenTemplate::news_inbox: layout_news_inbox(s, display, layout.canvas); break;
    case ScreenTemplate::transfer_status: layout_transfer_status(s, display, layout.canvas); break;
    case ScreenTemplate::previous_offers: layout_message_screen(s, display, layout.canvas); break;
    case ScreenTemplate::message_screen: layout_message_screen(s, display, layout.canvas); break;
    case ScreenTemplate::report_request: layout_report_request(s, display, layout.canvas); break;
    case ScreenTemplate::proposal_players: layout_proposal_players(s, display, layout.canvas); break;
    case ScreenTemplate::board_confidence: layout_board_confidence(s, display, layout.canvas); break;
    case ScreenTemplate::manager_statistics: layout_manager_statistics(s, display, layout.canvas); break;
    case ScreenTemplate::world_rankings: layout_world_rankings(s, display, layout.canvas); break;
    case ScreenTemplate::uefa_coefficients: layout_uefa_coefficients(s, display, layout.canvas); break;
    case ScreenTemplate::hall_of_fame: layout_hall_of_fame(s, display, layout.canvas); break;
    case ScreenTemplate::manager_status: layout_manager_status(s, display, layout.canvas); break;
    case ScreenTemplate::job_information: layout_job_information(s, display, layout.canvas); break;
    case ScreenTemplate::holiday: layout_holiday(s, display, layout.canvas); break;
    case ScreenTemplate::bid_rejection: layout_bid_rejection(s, display, layout.canvas); break;
    case ScreenTemplate::friendly_countries: layout_friendly_countries(s, display, layout.canvas); break;
    case ScreenTemplate::friendly_dates: layout_friendly_dates(s, display, layout.canvas); break;
    case ScreenTemplate::friendly_clubs: layout_friendly_clubs(s, display, layout.canvas); break;
    case ScreenTemplate::credits: layout_credits(s, display, layout.canvas); break;
    case ScreenTemplate::web_sites: layout_web_sites(s, display, layout.canvas); break;
    case ScreenTemplate::text_entry: layout_text_entry(s, display, layout.canvas); break;
    case ScreenTemplate::disciplinary: layout_disciplinary(s, display, layout.canvas); break;
    case ScreenTemplate::role_choice: layout_role_choice(s, display, layout.canvas); break;
    case ScreenTemplate::head_to_head: layout_head_to_head(s, display, layout.canvas); break;
    case ScreenTemplate::paged_table: layout_paged_table(s, display, layout.canvas); break;
    case ScreenTemplate::tabbed_page: layout_tabbed_page(s, display, layout.canvas); break;
    case ScreenTemplate::centered_dialog: layout_centered_dialog(s, display, layout.canvas); break;
    case ScreenTemplate::squad_numbers: layout_squad_numbers(s, display, layout.canvas); break;
    case ScreenTemplate::setup_choices: layout_setup_choices(s, display, layout.canvas); break;
    case ScreenTemplate::setup_name: layout_setup_name(s, display, layout.canvas); break;
    case ScreenTemplate::setup_list: layout_setup_list(s, display, layout.canvas, builder == 0x1033a780 ? 4 : 6); break;
    case ScreenTemplate::competition:
    case ScreenTemplate::competition_history: {
        guest::Cpu c(s);
        const auto history = c.u32(c.toc(-0x7bb0) + 0x10);
        const auto section = c.u32(history + 0x1c);
        const bool historical = screen_template(builder) == ScreenTemplate::competition_history;
        if (!historical && section == 1) layout_competition_stage(s, display, layout.canvas);
        else layout_competition_list(s, display, layout.canvas, section, historical);
        break;
    }
    case ScreenTemplate::match_report: layout_match_report(s, display, layout.canvas); break;
    case ScreenTemplate::daily_fixtures: layout_daily_fixtures(s, display, layout.canvas); break;
    case ScreenTemplate::latest_scores: layout_latest_scores(s, display, layout.canvas); break;
    case ScreenTemplate::training_schedule: layout_training_schedule(s, display, layout.canvas); break;
    case ScreenTemplate::training_coaches: layout_training_coaches(s, display, layout.canvas); break;
    case ScreenTemplate::training: layout_training(s, display, layout.canvas); break;
    case ScreenTemplate::nations_and_clubs: layout_nations_and_clubs(s, display, layout.canvas); break;
    case ScreenTemplate::search_tables: {
        guest::Cpu c(s);
        const auto history = c.u32(c.toc(-0x7bb0) + 0x10), engine = c.u32(history + 0x14);
        const auto settings = engine + 4 + c.u8(engine) * 0x2b0 + 0x29c;
        const bool report = (c.u32(settings) & 0x207f) == 0x2000;
        // The same 1600 page as the club and competition screens.
        const auto page = layout.page(1600);
        apply_recipe(s, display, layout, {search_grids, search_controls, {}, report, true, page});
        apply_search_controls(s, display, layout, page);
        break;
    }
    case ScreenTemplate::legacy: case ScreenTemplate::tactics: case ScreenTemplate::transfer_history: break;
    }
}
}
void layout_built_screen(State& s, std::uint32_t display, std::uint32_t builder) {
    lay_out_built_screen(s, display, builder);
    if (layout_observer) layout_observer(s, display, builder);
}
}

#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "ui_kit_screen.hpp"
#include "gui_guest_scope.hpp"
#include <algorithm>
#include <array>
#include <vector>

namespace cm::aot {
namespace {
// A profile's footer: the kit's row under the role line (40 below its top), right-aligned to the panel, one cell a column.
ui::ButtonRow staff_footer_row(const GuestScreen& screen, std::uint32_t grid, ScreenRect panel, int role_top) {
    return ui::buttons({panel.left, role_top + 40, panel.right, role_top + 75},
                       {std::min(ui::max_buttons, std::max(1u, unsigned(screen.columns(grid)))), 0, 0});
}
}
namespace {
struct AttributePair {
    std::array<std::uint32_t, 2> controls{};
};

// Original numeric attributes use decimal text; coaching style and other
// descriptions are localized strings. Empty reserved pairs stay in the grid.
bool is_rating(const guest::Cpu& c, std::uint32_t value) {
    const auto text = value + 0x78;
    const auto digit = [](unsigned ch) { return ch >= '0' && ch <= '9'; };
    return digit(c.u8(text)) && (!c.u8(text + 1) || (digit(c.u8(text + 1)) && !c.u8(text + 2)));
}
}

bool move_profile_arrow(const GuestScreen& screen, std::uint32_t control, int panel_left) {
    auto& c = screen.c;
    const auto old = screen.rect(control + 0x10);
    if (old != ScreenRect{105,15,120,35} && old != ScreenRect{115,130,130,150}) return false;
    const ScreenRect box{panel_left + 5, old.top, panel_left + 20, old.bottom};
    screen.write(control + 0x10, box);
    if (c.i32(control + 0x28) == old.left && c.i32(control + 0x2c) == old.right) {
        c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right);
    }
    return true;
}

// The other pages of a non-playing person's profile (Injuries & Bans, Contract, Transfer and History, and the
// Info page of a person without an attributes table, the club chairman) keep the frame of the Info page: the
// same bounded panel with the title, tabs, birth line and job title, the page's one table with the original
// number of rows (each at most 32px), the job title right under it and the compact Back/Next pair. Messages
// that the original centres in the table (no information, no contract) move with it.
void layout_staff_page(State& s, std::uint32_t display, GuiCanvas canvas, unsigned section) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const auto count = std::min<unsigned>(250, c.u16(display + 0x129da4));
    const auto controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    constexpr ScreenRect title{100,10,790,70}, name{100,25,790,55}, tabs{100,80,790,115}, bio{110,125,780,155},
                         menu{110,125,360,145}, footer{100,555,790,590};
    int body = -1;
    for (unsigned i = 0; i < count; ++i) {
        const auto box = screen.rect(screen.grid(i));
        if (box.left != 110 || box.right != 780 || box.bottom != 510 || box.height() < 100) continue;
        if (body >= 0) return;
        body = int(i);
    }
    if (body < 0 && section != 1) return;
    const auto old_body = body < 0 ? ScreenRect{110,160,780,510} : screen.rect(screen.grid(body));
    const int rows = body < 0 ? 16 : screen.rows(screen.grid(body));
    if (!rows || rows > 30) return;

    // The kit's profile page: one table, the job title 5 under it, the buttons 10 under that (40 kept under the table).
    const auto content = shell.content(160);
    ui::DetailsSpec spec{.area = {content.left, old_body.top, content.right, content.bottom}, .count = 1, .reserve = 40};
    spec.rows[0] = rows;
    const auto page = ui::details(spec);
    if (const auto reason = ui::problem(page, canvas); !reason.empty()) return ui::note_decline("staff page", {reason, "details"});
    const auto panel = page.panel;
    const ScreenRect body_box = page.table[0];
    const int role_top = page.line.top;

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    for (unsigned i = 0; i < count; ++i) {
        const auto area = screen.grid(i);
        const auto old = screen.rect(area);
        ScreenRect box = old;
        if (int(i) == body) box = body_box;
        else if (old == tabs) box = ui::upper_tab_bar(panel.left, panel.right);
        else if (old == title || old == name || old == bio) box = {panel.left, old.top, panel.right, old.bottom};
        else if (old == menu) box = {panel.left, old.top, panel.left + old.width(), old.bottom};
        else if (old == shell.footer() || old == footer) {
            // The kit's row under the role line, right-aligned to the panel.
            ui::place_row(screen, i, staff_footer_row(screen, area, panel, role_top), ui::control_count(screen));
            continue;
        } else continue;
        // Texts with explicit bounds (the name and its links, the birth line, a message in the table) are
        // centred in their grid by the builder: carry them with it.
        if (old == name || old == bio || int(i) == body) {
            const int shift = (box.left + box.right - old.left - old.right) / 2;
            for (unsigned j = 0; j < controls; ++j) {
                const auto at = screen.control(j);
                if (c.i16(at + 0x72) != int(i) || c.i32(at + 0x28) <= 0) continue;
                c.put32(at + 0x28, c.i32(at + 0x28) + shift);
                c.put32(at + 0x2c, c.i32(at + 0x2c) + shift);
            }
        }
        screen.write(area, box);
        screen.measure(area);
        screen.publish(area);
    }
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0) continue;
        const auto old = screen.rect(at + 0x10);
        ScreenRect box;
        if (move_profile_arrow(screen, at, panel.left)) continue;
        if (old == ScreenRect{660,4,785,24}) box = {panel.right - 130,4,panel.right - 5,24};
        else if (old == ScreenRect{110,515,780,545}) box = {panel.left, role_top, panel.right, role_top + 30};
        else if (old == ScreenRect{110,150,780,180}) box = {panel.left, old.top, panel.right, old.bottom};
        else continue;
        screen.write(at + 0x10, box);
        c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
        c.put32(at + 0x30, box.top); c.put32(at + 0x34, box.bottom);
    }
}

void layout_staff_profile(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const auto history = c.u32(c.toc(-0x7bb0) + 0x10);
    const auto section = c.u32(history + 0x14 + 8);
    if (section != 1) return layout_staff_page(s, display, canvas, section);
    const auto count = std::min<unsigned>(250, c.u16(display + 0x129da4));
    unsigned attributes = count;
    for (unsigned i = 0; i + 1 < count; ++i) {
        const auto grid = screen.grid(i), next = screen.grid(i + 1);
        if (screen.rect(grid).left == 110 && screen.rect(grid).top == 160 && screen.rect(grid).right == 780 &&
            screen.columns(grid) == 4 && screen.columns(next) == 2 &&
            screen.rect(next).top == screen.rect(grid).bottom + 5 && screen.rect(next).right == 780) { attributes = i; break; }
    }
    // A player who is also staff (a player-manager or player-coach) has the same Info page in his staff view, with
    // his season's seven-row summary (and the grid behind it) 5 under the preferences: the job title follows it.
    const bool playing = c.u32(c.u32(history + 0x14) + 0x14) != 0;
    if (attributes == count) {
        if (playing) return ui::note_decline("staff profile", {"missing", "attributes"});
        return layout_staff_page(s, display, canvas, 1);
    }
    const auto stats = screen.grid(attributes), prefs = screen.grid(attributes + 1);
    const int rows = screen.rows(stats), pref_rows = screen.rows(prefs);
    if (!rows || rows > 30 || !pref_rows || pref_rows > 30) return ui::note_decline("staff profile", {"rows", "attributes"});
    const auto original_stats = screen.rect(stats), original_prefs = screen.rect(prefs);
    int summary = -1;
    for (unsigned i = 0; i < count; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if (box.left != 110 || box.right != 780 || box.top != original_prefs.bottom + 5 || screen.columns(grid) != 12 ||
            screen.rows(grid) != 7) continue;
        if (summary >= 0) return ui::note_decline("staff profile", {"ambiguous", "summary"});
        summary = int(i);
    }
    if (playing != (summary >= 0)) return ui::note_decline("staff profile", {"shape", "summary"});
    const auto original_summary = summary >= 0 ? screen.rect(screen.grid(unsigned(summary))) : ScreenRect{};
    const auto original_last = summary >= 0 ? original_summary : original_prefs;
    const auto controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    std::array<AttributePair, 60> pairs{};
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != int(attributes)) continue;
        const auto col = c.u32(at + 0x20), row = c.u32(at + 0x24);
        if (col >= 4 || row >= unsigned(rows)) return ui::note_decline("staff profile", {"cell", "attributes"});
        pairs[(col / 2) * rows + row].controls[col % 2] = at;
    }
    int descriptions = 0;
    for (int i = 0; i < 2 * rows; ++i) {
        const auto [label, value] = pairs[i].controls;
        if (!label || !value) return ui::note_decline("staff profile", {"pair", "attributes"});
        if (!is_rating(c, value)) ++descriptions;
    }

    // The kit's profile page (ui::details): the panel at most 1500 and centered, rows at most 32, the job title 5 under the
    // tables. Narrow, the ratings table and the preferences 5 under it. Wide (a 1020 panel), the ratings on the left and the
    // descriptions then the preferences on the right: one stack of the taller side's lines, its gap in the reserve.
    const auto content = shell.content(original_stats.top);
    const bool wide = std::min(ui::token::details_cap, content.width()) >= 1020;
    const int lines = wide ? std::max(2 * rows - descriptions, descriptions + pref_rows) : rows + pref_rows;
    ui::DetailsSpec spec{.area = {content.left, original_stats.top, content.right, content.bottom}};
    if (wide) {
        spec.count = lines > 30 ? 2 : 1; spec.reserve = 40;
        spec.rows[0] = std::min(lines, 30); spec.rows[1] = lines - 30;
    } else {
        spec.count = 2; spec.rows[0] = rows; spec.rows[1] = pref_rows; spec.gap[1] = 5;
    }
    // The summary closes the stack, 5 under the preferences (wide, the stack's own 5 moves from the reserve to its gap).
    if (summary >= 0) {
        spec.rows[spec.count] = 7;
        spec.gap[spec.count] = wide ? 10 : 5;
        ++spec.count;
        if (wide) spec.reserve = 35;
    }
    const auto page = ui::details(spec);
    if (const auto reason = ui::problem(page, canvas); !reason.empty()) return ui::note_decline("staff profile", {reason, "details"});
    const auto panel = page.panel;
    const int line = page.pitch;
    auto stats_box = panel, prefs_box = panel;
    if (wide) {
        prefs_box.top += descriptions * line + 5;
        prefs_box.bottom = prefs_box.top + pref_rows * line;
        stats_box.bottom = panel.top + (2 * rows - descriptions) * line;
    } else {
        stats_box = page.table[0]; prefs_box = page.table[1];
    }
    const auto summary_box = summary >= 0 ? page.table[page.count - 1] : ScreenRect{};
    const int role_top = summary >= 0 ? summary_box.bottom + 5 : std::max(stats_box.bottom, prefs_box.bottom) + 5;

    if (wide) {
        // Keep the preferences value column at least as wide as in the original.
        const std::array<FormTrack, 3> tracks{{{334,1},{16},{670,1}}};
        const auto columns = form_tracks(panel, tracks, true);
        prefs_box.left = columns[2].left;
        const int pref_value = prefs_box.left + prefs_box.width() * 3 / 10;
        const int rating_value = columns[0].right - 68;
        int number_row = 0, text_row = 0;
        for (int i = 0; i < 2 * rows; ++i) {
            const auto [label, value] = pairs[i].controls;
            const bool numeric = is_rating(c, value);
            const auto side = numeric ? columns[0] : columns[2];
            const int top = panel.top + line * (numeric ? number_row++ : text_row++);
            const int divider = numeric ? rating_value : pref_value;
            // Explicit bounds are used by the original renderer and picker.
            // Preserve the grid's ordered cells and their command payloads.
            c.put32(label + 0x28, side.left); c.put32(label + 0x2c, divider - 1);
            c.put32(value + 0x28, divider + 1); c.put32(value + 0x2c, side.right);
            for (const auto at : {label, value}) {
                c.put32(at + 0x30, top); c.put32(at + 0x34, top + line - 2);
            }
        }
        stats_box.bottom = std::max(stats_box.bottom, prefs_box.top - 5);
    }

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    for (unsigned i = 0; i < count; ++i) {
        const auto area = screen.grid(i);
        const auto old = screen.rect(area);
        auto box = old;
        if (area == stats) box = stats_box;
        else if (area == prefs) box = prefs_box;
        else if (summary >= 0 && old == original_summary) box = summary_box;
        else if (old == ScreenRect{100,10,790,70} || old == ScreenRect{100,25,790,55} ||
                 old == ScreenRect{100,80,790,115} || old == ScreenRect{110,125,780,155})
            box = {panel.left,old.top,panel.right,old.bottom};
        else if (old == shell.footer() || old == ScreenRect{100,555,790,590}) {
            // The kit's row under the role line, right-aligned to the panel.
            ui::place_row(screen, i, staff_footer_row(screen, area, panel, role_top), ui::control_count(screen));
            continue;
        } else continue;

        if (old == ScreenRect{100,25,790,55} || old == ScreenRect{110,125,780,155} || (summary >= 0 && old == original_summary)) {
            const int shift = (box.left + box.right - old.left - old.right) / 2;
            for (unsigned j = 0; j < controls; ++j) {
                const auto at = screen.control(j);
                if (c.i16(at + 0x72) != int(i) || !c.i32(at + 0x28)) continue;
                c.put32(at + 0x28, c.i32(at + 0x28) + shift);
                c.put32(at + 0x2c, c.i32(at + 0x2c) + shift);
            }
        }
        screen.write(area, box);
        screen.measure(area);
        screen.publish(area);
    }
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0) continue;
        const auto old = screen.rect(at + 0x10);
        ScreenRect box;
        if (move_profile_arrow(screen, at, panel.left)) continue;
        if (old == ScreenRect{660,4,785,24}) box = {panel.right - 130,4,panel.right - 5,24};
        else if (old == ScreenRect{110,original_last.bottom + 5,780,original_last.bottom + 35})
            box = {panel.left,role_top,panel.right,role_top + 30};
        else continue;
        screen.write(at + 0x10, box);
        c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
        c.put32(at + 0x30, box.top); c.put32(at + 0x34, box.bottom);
    }
}

// Compare Players (0x1038e350, opened through 0x10389bf0 for the two players of the manager's comparison list):
// the names, their ages and nations, then one stack of tables (the attributes in three pairs of columns, the
// positions, the legend, the better/equal line), the positions as the job title line and Back/Next. The stack
// keeps the classic order, rows and gaps; the tables take the panel's width of the profile pages and every row at
// most 32px. The text that spans the last two columns of the attributes (the season heading) follows them.
void layout_compare_players(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const auto count = std::min<unsigned>(250, c.u16(display + 0x129da4));
    const auto controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    constexpr ScreenRect title{100,10,790,70}, name{100,25,790,55}, footer{100,555,790,590}, bio{110,80,780,110};
    struct Band { int top, bottom, rows; };
    std::vector<Band> bands;
    for (unsigned i = 0; i < count; ++i) {
        const auto box = screen.rect(screen.grid(i));
        if (box.left != 110 || box.right != 780 || box == bio || box.top < 115 || box.bottom > 510) continue;
        const int rows = screen.rows(screen.grid(i));
        const auto same = std::find_if(bands.begin(), bands.end(), [&](const Band& b) { return b.top == box.top && b.bottom == box.bottom; });
        if (same == bands.end()) bands.push_back({box.top, box.bottom, rows});
        else same->rows = std::max(same->rows, rows);
    }
    std::sort(bands.begin(), bands.end(), [](const Band& a, const Band& b) { return a.top < b.top; });
    if (bands.empty() || bands.size() > ui::details_max) return ui::note_decline("compare players", {"count", "tables"});
    for (std::size_t i = 0; i < bands.size(); ++i) {
        if (bands[i].rows < 1 || bands[i].rows > 30 || bands[i].bottom <= bands[i].top) return ui::note_decline("compare players", {"rows", "tables"});
        if (i + 1 < bands.size() && bands[i + 1].top < bands[i].bottom) return ui::note_decline("compare players", {"overlap", "tables"});
    }
    constexpr ScreenRect job_line{110,515,780,545};
    const int job_gap = job_line.top - bands.back().bottom;
    if (job_gap < 0) return ui::note_decline("compare players", {"shape", "positions line"});
    // The kit's profile page: the stack in its classic order and gaps, the positions line where the classic one is.
    const auto content = shell.content(115);
    ui::DetailsSpec spec{.area = {content.left, bands.front().top, content.right, content.bottom}, .count = unsigned(bands.size()),
                         .reserve = 30 + job_gap, .line_gap = job_gap};
    for (std::size_t i = 0; i < bands.size(); ++i) {
        spec.rows[i] = bands[i].rows;
        spec.gap[i] = i ? bands[i].top - bands[i - 1].bottom : 0;
    }
    const auto page = ui::details(spec);
    if (const auto reason = ui::problem(page, canvas); !reason.empty()) return ui::note_decline("compare players", {reason, "details"});
    const auto panel = page.panel;
    std::vector<Band> placed = bands;
    for (std::size_t i = 0; i < bands.size(); ++i) { placed[i].top = page.table[i].top; placed[i].bottom = page.table[i].bottom; }
    const int role_top = page.line.top;

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    for (unsigned i = 0; i < count; ++i) {
        const auto area = screen.grid(i);
        const auto old = screen.rect(area);
        ScreenRect box = old;
        const auto band = std::find_if(bands.begin(), bands.end(), [&](const Band& b) { return b.top == old.top && b.bottom == old.bottom; });
        const bool in_stack = old.left == 110 && old.right == 780 && band != bands.end() && old != bio;
        // The attribute table's columns, before and after: the season heading spans its last two.
        const bool attributes = in_stack && screen.columns(area) == 6;
        const int span_left = attributes ? old.left + c.i32(area + 0x1c + 4 * 4) : 0, span_right = attributes ? old.left + c.i32(area + 0x10c + 5 * 4) : 0;
        if (in_stack) {
            const auto& at = placed[std::size_t(band - bands.begin())];
            box = {panel.left, at.top, panel.right, at.bottom};
        } else if (old == title || old == name || old == bio) box = {panel.left, old.top, panel.right, old.bottom};
        else if (old == shell.footer() || old == footer) {
            // The kit's row under the role line, right-aligned to the panel.
            ui::place_row(screen, i, staff_footer_row(screen, area, panel, role_top), ui::control_count(screen));
            continue;
        } else continue;
        screen.write(area, box);
        screen.measure(area);
        const int shift = (box.left + box.right - old.left - old.right) / 2;
        for (unsigned j = 0; j < controls; ++j) {
            const auto at = screen.control(j);
            if (c.i16(at + 0x72) != int(i) || c.i32(at + 0x28) <= 0) continue;
            if (attributes && c.i32(at + 0x28) == span_left && c.i32(at + 0x2c) == span_right) {
                c.put32(at + 0x28, box.left + c.i32(area + 0x1c + 4 * 4));
                c.put32(at + 0x2c, box.left + c.i32(area + 0x10c + 5 * 4));
            } else {
                c.put32(at + 0x28, c.i32(at + 0x28) + shift);
                c.put32(at + 0x2c, c.i32(at + 0x2c) + shift);
            }
        }
        screen.publish(area);
    }
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0 || move_profile_arrow(screen, at, panel.left) || screen.rect(at + 0x10) != job_line) continue;
        const ScreenRect box{panel.left, role_top, panel.right, role_top + 30};
        screen.write(at + 0x10, box);
        c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
        c.put32(at + 0x30, box.top); c.put32(at + 0x34, box.bottom);
    }
}
}

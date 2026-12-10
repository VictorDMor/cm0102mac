#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "ui_kit_screen.hpp"
#include <algorithm>
#include <array>

namespace cm::aot {
// Loan editing (a seven-column form at 110,165-780,545 with a Restore link at 530,140-780,160), the three confirmation
// builders and the message screens of the same shape (screen_layout.hpp): a title, a subtitle, one content panel and a
// footer of one to three buttons. Original builders retain all state and controls. The pass makes a kit dialog
// (ui_kit.hpp) of them: the panel centered under the title bars and at most 800 wide, as tall as its rows at 28 pixels
// (less when the canvas is short, never less than the original's; a panel that already scrolls keeps its scrollbar and gutter), with the kit's footer row
// right-aligned under it. It declines (classic geometry) any other arrangement.
void layout_negotiation_dialog(State& s, std::uint32_t display, GuiCanvas canvas, bool loan_terms) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = loan_terms ? "loan terms" : "negotiation confirmation";
    const ScreenLayout shell{canvas}, classic{GuiCanvas{}};
    constexpr ScreenRect restore_box{530, 140, 780, 160};
    int title = -1, fields = -1, restore = -1, footer = -1;
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto box = screen.rect(screen.grid(i));
        if (box == classic.title()) title = int(i);
        if (box == ScreenRect{110, 140, 780, 545} || (loan_terms && box == ScreenRect{110, 165, 780, 545})) fields = int(i);
        if (loan_terms && box == restore_box) restore = int(i);
        if (box == classic.footer()) footer = int(i);
    }
    if (fields < 0) return ui::note_decline(name, {"missing", "fields"});
    if (footer < 0) return ui::note_decline(name, {"missing", "footer"});
    const auto fields_grid = screen.grid(fields), footer_grid = screen.grid(footer);
    const auto old = screen.rect(fields_grid);
    const unsigned rows = screen.rows(fields_grid), buttons = screen.columns(footer_grid);
    if (!rows || rows > 30 || c.u32(fields_grid + 0x18) != 2) return ui::note_decline(name, {"rows", "fields"});
    if (screen.columns(fields_grid) != (loan_terms ? 7u : 1u)) return ui::note_decline(name, {"columns", "fields"});
    if (screen.rows(footer_grid) != 1 || buttons < 1 || buttons > 3) return ui::note_decline(name, {"shape", "footer"});

    // The panel: as tall as its rows, no taller than the canvas leaves above the footer row, and never shorter than the
    // original's grid (its rows then keep their 20 px under font 3's 21 px lines; the footer row falls in the bottom band,
    // where the original has it).
    const auto content = shell.content(old.top);
    const int under = ui::token::section + ui::token::button_height;
    const int panel_height = std::max(old.height(), std::min(int(rows) * ui::token::row_game + 16, content.height() - under));
    const auto d = ui::dialog(canvas, {content.top, panel_height, ui::token::dialog_cap, {buttons, 0, 0}});
    if (const auto reason = ui::problem(d, canvas); !reason.empty()) return ui::note_decline(name, {reason, "dialog"});
    const auto& body = d.panel;
    const int gutter = c.i32(fields_grid + 0x14) + 1 > int(rows) ? 22 : 0;
    auto field_space = body; field_space.right -= gutter;
    // A wrapped confirmation and its links need the same text origin. At the narrow overflow limit keep the original
    // geometry rather than independently clipping a paragraph and moving its clickable words.
    if (!loan_terms && field_space.width() < old.width()) return ui::note_decline(name, {"narrower than built", "fields"});
    const std::array<FormTrack, 7> columns{{{32}, {335 - gutter, 1}, {32}, {168}, {32}, {32}, {32}}};
    const auto tracks = loan_terms ? form_tracks(field_space, columns, true) : std::vector<ScreenRect>{};
    // Confirmation messages keep their original wrapping and measured links together in a centered text column; their glyphs never stretch.
    const int shift = loan_terms ? body.left - old.left : (field_space.left + field_space.right - old.left - old.right) / 2;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        const int owner = c.i16(at + 0x72), left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
        if (title >= 0 && owner == title && left && right) {
            const auto box = DetailsLayout::centered_text({left, 0, right, 0}, classic.title(), shell.title());
            c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
        } else if (owner == fields) {
            if (left && right) {
                const int edge = field_space.right - (loan_terms ? 10 : 5);
                // Full paragraph backgrounds grow; measured clickable spans move by the same offset and retain their measured widths.
                const int end = std::max(field_space.left + 2, loan_terms && !c.u32(at + 8) && right == 770 ? edge : std::min(right + shift, edge));
                c.put32(at + 0x28, std::clamp(left + shift, field_space.left + 2, end));
                c.put32(at + 0x2c, end);
            } else if (loan_terms) {
                const unsigned col = c.u32(at + 0x20);
                if (col < tracks.size()) { c.put32(at + 0x28, tracks[col].left + 2); c.put32(at + 0x2c, tracks[col].right - 2); }
            }
        } else if (owner < 0) {
            const auto before = screen.rect(at + 0x10);
            const auto after = before == classic.title() ? shell.title() : before == classic.subtitle() ? shell.subtitle() : before;
            if (after == before) continue;
            screen.write(at + 0x10, after);
            c.put32(at + 0x28, after.left); c.put32(at + 0x2c, after.right);
            c.put32(at + 0x30, after.top); c.put32(at + 0x34, after.bottom);
        }
    }
    commit.grid(fields_grid, body);
    if (title >= 0) commit.grid(screen.grid(title), shell.title());
    if (restore >= 0) commit.grid(screen.grid(restore), {body.right - 250, restore_box.top, body.right, restore_box.bottom});
    commit.button_row(unsigned(footer), d.row, controls);
}
}

#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
// The two text entry dialogs of the person screens: the player's nickname (builder 0x103ac1c0, opener 0x103ac0d0:
// Cancel, Remove, OK) and Send Message to a person or the manager (builder 0x102d0500, opener 0x102d02b0: Cancel,
// Send). Each is a title, a subtitle, one edit control at 150,310-740,370 and a footer grid of two or three buttons
// at 100,555-790,590. The original builders keep every text, the editing control and each command; this pass makes
// a kit dialog (ui_kit.hpp) of them: the edit control is the panel, centered under the title bars and at most 800 wide,
// in the upper third of the content area, with the kit's footer row right-aligned under it. It declines (classic
// geometry) any other arrangement.
void layout_text_entry(State& s, std::uint32_t display, GuiCanvas canvas) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "text entry";
    constexpr ScreenRect input_box{150, 310, 740, 370}, footer_classic{100, 555, 790, 590};
    const ScreenLayout shell{canvas}, classic{GuiCanvas{}};
    // Binding: the footer (classic, or already at the shell's footer), the one edit control, nothing else of our own.
    int footer = -1, input = -1;
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        if ((box == footer_classic || box == shell.footer()) && screen.rows(grid) == 1 && screen.columns(grid) >= 2 && screen.columns(grid) <= 3) {
            if (footer >= 0) return ui::note_decline(name, {"ambiguous", "footer"});
            footer = int(i);
        }
    }
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) >= 0 || screen.rect(at + 0x10) != input_box) continue;
        if (input >= 0) return ui::note_decline(name, {"ambiguous", "input"});
        input = int(i);
    }
    if (footer < 0) return ui::note_decline(name, {"missing", "footer"});
    if (input < 0) return ui::note_decline(name, {"missing", "input"});
    const ScreenRect kept[]{shell.title(), shell.subtitle(), classic.title(), classic.subtitle(), input_box};
    if (const auto decline = ui::bind_standalone(screen, kept)) return ui::note_decline(name, decline);
    const unsigned buttons = screen.columns(screen.grid(footer));

    // Geometry: the edit control keeps its height; the block sits a third of the way down the free space.
    const auto content = shell.content(145);
    const int under = ui::token::section + ui::token::button_height;
    if (input_box.height() + under > content.height()) return ui::note_decline(name, {"canvas too small", "dialog"});
    const int top = content.top + std::max(0, (content.height() - input_box.height() - under) / 3);
    const auto d = ui::dialog(canvas, {top, input_box.height(), ui::token::dialog_cap, {buttons, 0, 0}});
    if (const auto reason = ui::problem(d, canvas); !reason.empty()) return ui::note_decline(name, {reason, "dialog"});

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    const auto at = screen.control(unsigned(input));
    const auto& box = d.panel;
    screen.write(at + 0x10, box);
    c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right);
    c.put32(at + 0x30, box.top); c.put32(at + 0x34, box.bottom);
    commit.button_row(unsigned(footer), d.row, controls);
}
}

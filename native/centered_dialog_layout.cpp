#include "paged_screen_layout.hpp"
#include "ui_kit_screen.hpp"

namespace cm::aot {
// A modal dialog the builder places at fixed coordinates inside the classic 800x600 window, such as the tournament setup
// of the friendly tour (builder 0x10046de0, opener 0x10046c80: a frame at 170,137-719,461, the option rows in a
// four-column grid and a Cancel/OK footer inside the frame). The dialog is small and self-contained, so on a larger canvas it
// is not stretched: the whole dialog keeps its size and its internal layout and moves to the middle of the canvas, every grid, standalone
// control and measured text area by the same offset, which is the canvas' extra width and height halved (a first grid that fills the window is a backdrop
// under the dialog, such as the saved game's Info screen at 0x100ef840, and grows to the canvas instead). It declines
// (classic geometry) a screen whose first grid is not a frame that holds all the others. Its binding, declines and commit
// are the kit's (ui_kit_screen.hpp); its geometry is a translation, not a kit dialog, since the dialog keeps its own layout.
void layout_centered_dialog(State& s, std::uint32_t display, GuiCanvas canvas) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "centered dialog";
    const unsigned grids = ui::grid_count(screen), controls = ui::control_count(screen);
    if (!grids) return ui::note_decline(name, {"missing", "frame"});
    const auto frame = screen.rect(screen.grid(0));
    constexpr ScreenRect window{0, 0, 800, 600};
    if (frame.left < window.left || frame.top < window.top || frame.right > window.right || frame.bottom > window.bottom || frame.width() < 100 || frame.height() < 60)
        return ui::note_decline(name, {"shape", "frame"});
    for (unsigned i = 1; i < grids; ++i) {
        const auto box = screen.rect(screen.grid(i));
        if (box.left < frame.left || box.top < frame.top || box.right > frame.right || box.bottom > frame.bottom) return ui::note_decline(name, {"outside the frame", "grids"});
    }
    const int dx = (canvas.width - 800) / 2, dy = (canvas.height - 600) / 2;
    const bool backdrop = frame.left == 0 && frame.top == 0 && frame.right >= 799 && frame.bottom >= 599;
    if (!dx && !dy && !(backdrop && !canvas.original())) return;

    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        // Measured text areas (x at +0x28/+0x2c, y at +0x30/+0x34) of every control, and the standalone controls' own rectangles.
        if (c.i32(at + 0x28) || c.i32(at + 0x2c)) { c.put32(at + 0x28, c.i32(at + 0x28) + dx); c.put32(at + 0x2c, c.i32(at + 0x2c) + dx); }
        if (c.i32(at + 0x30) || c.i32(at + 0x34)) { c.put32(at + 0x30, c.i32(at + 0x30) + dy); c.put32(at + 0x34, c.i32(at + 0x34) + dy); }
        if (c.i16(at + 0x72) < 0) {
            const auto box = screen.rect(at + 0x10);
            if (box.right > box.left || box.bottom > box.top) screen.write(at + 0x10, {box.left + dx, box.top + dy, box.right + dx, box.bottom + dy});
        }
    }
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        // A frame as large as the window is the backdrop of the dialog (the saved game's Info screen): it covers the whole canvas.
        commit.grid(grid, i == 0 && backdrop ? ScreenRect{0, 0, canvas.width - 1, canvas.height - 1} : ScreenRect{box.left + dx, box.top + dy, box.right + dx, box.bottom + dy});
    }
}
}

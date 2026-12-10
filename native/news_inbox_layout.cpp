#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "ui_kit_screen.hpp"
#include <algorithm>
#include <array>

namespace cm::aot {
// The news inbox. Its builder (news_screens_draw.cpp) owns the geometry: the list and the reading pane come from
// `ui::split` (stacked below a 1480 canvas, side by side from it) and the row capacity and rich-text wrapping are its own. This
// pass gives the headline list a compact date column, widens the title and the shared tab strips to the canvas, and
// measures and publishes them.
void layout_news_inbox(State& s, std::uint32_t display, GuiCanvas canvas) {
    ui::Stopwatch stopwatch;
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const char* const name = "news inbox";
    const auto history = c.u32(c.toc(-0x7bb0) + 0x10);
    const auto tab = c.u32(history + 0x1c);
    const auto list = c.u32(history + 0x14 + (11 + tab * 3) * 8);
    const unsigned count = ui::grid_count(screen);
    if (list >= count) return ui::note_decline(name, {"missing", "list"});
    const auto panel = screen.rect(screen.grid(list));
    const auto rows = screen.rows(screen.grid(list));
    if (panel.left != 110 || panel.top != 125 || screen.columns(screen.grid(list)) != 2 || !rows || rows > 30)
        return ui::note_decline(name, {"shape", "list"});
    auto usable = panel;
    if (c.i32(screen.grid(list) + 0x14) + 1 > rows) usable.right -= 22;  // the scrollbar's gutter
    // The date column is 130; the headline takes the rest, at least 200 (side by side, the list is at least the classic 670).
    const std::array<FormTrack, 2> columns{{{130}, {200, 1}}};
    const auto tracks = form_tracks(usable, columns, true);
    if (tracks.size() != 2 || tracks[1].right > usable.right) return ui::note_decline(name, {"narrow", "list"});
    const auto title = ScreenLayout{canvas}.title();
    stopwatch.commit_starts();
    const ui::Commit commit(s, c, screen);
    const unsigned controls = ui::control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) == int(list)) {
            const auto col = c.u32(at + 0x20);
            if (col < tracks.size()) commit.bounds(at, {tracks[col].left, 0, tracks[col].right - (col == 0 ? 2 : 0), 0});
        } else if (c.i16(at + 0x72) < 0 && screen.rect(at + 0x10) == ScreenRect{100, 10, 790, 70}) {
            commit.move(at, title);
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        auto box = screen.rect(screen.grid(i));
        if (box.left == 100 && box.right == 790 && box.height() == 35 && (box.top == 80 || box.top == canvas.height - 90)) {
            box.right = canvas.width - 10;
            commit.grid(screen.grid(i), box);
        } else if (i == list) {
            commit.grid(screen.grid(i), box);
        }
    }
}
}

#include "form_layout.hpp"
#include "guest_screen.hpp"
#include "gui_guest_scope.hpp"

namespace cm::aot {
// MATCH_SCREENS' Latest Scores screen (builder 0x1028ee30, opened by 0x1028eca0 for a group of the match day's queue):
// title, the competition's name with its link, the sublist switcher and the three pager controls in the subtitle
// band, one four-column list of the results at 110,145-780,535 (the builder fixes its 17 rows) and the Back/Next
// footer. The list is bounded and centred; everything else follows its edges.
void layout_latest_scores(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    const ScreenLayout shell{canvas};
    const unsigned grids = std::min<unsigned>(250, c.u16(display + 0x129da4));
    int body = -1, footer_grid = -1;
    for (unsigned i = 0; i < grids; ++i) {
        const auto at = screen.grid(i);
        const auto box = screen.rect(at);
        if (box == ScreenRect{110,145,780,535} && c.u32(at + 0x18) == 2 && screen.columns(at) == 4) body = int(i);
        else if ((box == shell.footer() || box == ScreenRect{100,555,790,590}) && c.u32(at + 0x18) == 1 &&
                 screen.columns(at) == 2 && screen.rows(at) == 1) footer_grid = int(i);
    }
    if (body < 0 || footer_grid < 0) return;
    const auto before = screen.rect(screen.grid(body));
    const int rows = screen.rows(screen.grid(body));
    if (rows <= 0 || rows > 30) return;
    auto available = shell.content(before.top);
    available.bottom -= 10; // The original 20px gap above the footer, less the footer's own 10px margin.
    const int width = std::min(1320, available.width());
    available.left += (available.width() - width) / 2;
    available.right = available.left + width;
    const int height = std::clamp(available.height(), before.height(), std::max(before.height(), rows * 28 + 16));
    const ScreenRect panel{available.left, before.top, available.right, before.top + height};
    const ScreenRect footer{panel.right - 340, canvas.height - 45, panel.right, canvas.height - 10};
    const int lead = panel.left - before.left, trail = panel.right - before.right;

    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    const unsigned controls = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    for (unsigned i = 0; i < controls; ++i) {
        const auto control = screen.control(i);
        const int owner = c.i16(control + 0x72);
        if (owner == body) {
            // The competition headings and their underlines carry measured text bounds (0x102988f0).
            const int left = c.i32(control + 0x28), right = c.i32(control + 0x2c);
            if (left == 125 && right > left) {
                c.put32(control + 0x28, left + lead);
                c.put32(control + 0x2c, right + lead);
            }
            continue;
        }
        if (owner >= 0) continue;
        const auto old = screen.rect(control + 0x10);
        auto box = old;
        if (old == ScreenRect{100,10,790,70} || old == shell.title()) box = {panel.left - 10, 10, panel.right + 10, 70};
        else if (old == ScreenRect{100,80,790,125}) box = {panel.left - 10, 80, panel.right + 10, 125};
        else if (old == ScreenRect{145,80,640,125}) box = {panel.left + 35, 80, panel.right - 140, 125};
        else if (old == ScreenRect{105,85,120,105}) box = {old.left + lead, old.top, old.right + lead, old.bottom};
        else if (old.top == 85 && old.bottom == 105 && old.left >= 666 && old.right <= 785)
            box = {old.left + trail, old.top, old.right + trail, old.bottom};
        else continue;
        screen.write(control + 0x10, box);
        c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right);
        c.put32(control + 0x30, box.top); c.put32(control + 0x34, box.bottom);
    }
    screen.write(screen.grid(body), panel);
    screen.measure(screen.grid(body));
    screen.publish(screen.grid(body));
    const auto navigation = screen.grid(footer_grid);
    screen.write(navigation, footer);
    c.put8(navigation + 0xbb2, 1); c.put8(navigation + 0xbb3, 1);
    screen.measure(navigation);
    screen.publish(navigation);
}
}

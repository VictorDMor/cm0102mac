#include "club_squad_screen.hpp"
#include "club_squad_guest.hpp"
#include "adaptive_gui.hpp"

namespace cm::aot {
namespace {
using namespace ui::squad;
using Colour = std::uint16_t;
constexpr auto night = rgb(9, 19, 35), panel = rgb(16, 31, 50), raised = rgb(35, 56, 80), rule = rgb(41, 64, 87);

// The original screen can repaint a scrolled grid from a saved bitmap.
// Only paint stationary details here. A player's slot, status and text
// travel with that player's controls on every partial redraw.
class Backdrop {
    int width, height;
    std::vector<std::uint8_t> bytes;

public:
    explicit Backdrop(GuiCanvas canvas) : width(canvas.width), height(canvas.height), bytes(width * height * 2) {}
    void fill(ScreenRect rect, Colour colour, int radius = 0) {
        const int top = std::max(rect.top, 0), bottom = std::min(rect.bottom, height);
        for (int y = top; y < bottom; ++y) {
            const auto edge = std::min(y - top, bottom - y - 1);
            const auto inset = edge < radius ? (radius - edge + 1) * (radius - edge + 1) / (radius + 2) : 0;
            const auto left = std::max(rect.left + inset, 0), right = std::min(rect.right - inset, width);
            for (int x = left; x < right; ++x) {
                const int k = 2 * (y * width + x);
                bytes[k] = colour >> 8;
                bytes[k + 1] = colour & 0xff;
            }
        }
    }
    void button(ScreenRect box, Colour border, Colour colour, int radius = 5) {
        fill(box, border, radius);
        fill({box.left + 1, box.top + 1, box.right - 1, box.bottom - 1}, colour, radius - 1);
    }
    void sorted(ScreenRect box, bool reversed, int characters) {
        fill(box, rgb(21, 66, 79));
        fill({box.left, box.bottom - 2, box.right, box.bottom}, ink::mint);
        if (box.width() < std::max(57, characters * 8 + 24)) return;
        const int x = box.right - 8, y = (box.top + box.bottom) / 2;
        for (int j = 0; j < 4; ++j) {
            const auto top = y + (reversed ? 1 - j : j - 2);
            fill({x - j, top, x + j + 1, top + 1}, ink::mint);
        }
    }
    void publish(State& s, Address pixels, int stride) {
        if (stride == width * 2) return s.memory.copy_in(pixels, bytes);
        std::vector<std::uint8_t> row(width * 2);
        for (int y = 0; y < height; ++y) {
            std::copy_n(bytes.begin() + 2 * y * width, 2 * width, row.begin());
            s.memory.copy_in(pixels + y * stride, row);
        }
    }
};

void background(Backdrop& out, const Page& p, GuiCanvas canvas) {
    const auto& c = p.c;
    const auto area = p.body();
    const auto body = p.rect(area);
    const int right = body.right - (c.u8(area + 0xbef) ? 22 : 0);
    out.fill({0, 0, canvas.width, canvas.height}, night);
    out.fill({body.left - 8, 118, body.right + 8, canvas.height - 94}, panel, 7);
    out.fill({body.left, body.top, body.right, body.bottom}, rgb(12, 25, 43));
    const auto rows = std::min<int>(p.rows(area), p.size(area) ? c.i32(area + 0x14) + 1 : 0);
    for (int i = 0; i < rows; ++i) {
        const int top = body.top + c.i32(area + 0x94 + i * 4);
        const int bottom = body.top + c.i32(area + 0x184 + i * 4);
        out.fill({body.left, top, right, bottom + 1}, i % 2 ? rgb(21, 39, 60) : rgb(16, 32, 50));
        out.fill({body.left, bottom + 1, right, bottom + 2}, rgb(27, 45, 66));
    }
    const auto count = ui::control_count(p);
    const auto filter_top = c.i32(p.control(count - 1) + 0x14);
    const auto height = c.i32(p.control(count - 1) + 0x1c) - filter_top;
    const auto heading = ScreenRect{body.left, body.top - height - 1, right, body.top - 1};
    out.fill(heading, raised, 3);

    for (unsigned i = 0; i < count; ++i) {
        const auto at = p.control(i);
        const int owner = p.owner(at);
        if (owner != -1 && (!p.valid_owner(owner) || unsigned(owner) == p.setting(11) || p.parent(p.grid(owner)) != -1))
            continue;
        auto box = p.rect(at + 0x10);
        if (box.left < body.left || box.right > body.right || box.height() <= 0) continue;
        const auto action = p.action(at);
        if (box.top == 125) {
            if (owner == -1 && box.width() == 41)
                out.button(box, rgb(38, 111, 112), rgb(18, 69, 76));
            else if (owner >= 0 || action == view_action) {
                if (action == 0x25)
                    out.button(box, rgb(109, 59, 75), rgb(60, 36, 53));
                else if (action == view_action)
                    out.button(box, rgb(42, 97, 143), rgb(21, 57, 92));
                else
                    out.button(box, rgb(61, 84, 112), raised);
            }
        } else if (owner == -1 && action == filter_action) {
            if (c.u16(at + 0x70) == ink::night)
                out.fill(box, ink::mint, 6);
            else
                out.button(box, rule, rgb(24, 42, 65), 6);
        } else if (box.top >= heading.top && box.bottom <= body.top) {
            if (c.u16(at + 0x70) == ink::mint) {
                // A first click on age, fitness or performance puts the
                // largest values first. Text and lineup order start ascending.
                const auto key = p.value(at);
                const bool high_first = action == 13 || action == 14 ||
                                        (key >= 0x80 && key != 0x1000 && key != nationality && key != 0x40000);
                int length = 0;
                while (length < 255 && c.u8(at + 0x78 + length)) ++length;
                out.sorted(box, high_first != ((p.setting(8) & reverse) != 0), length);
            }
        } else if (owner >= 0 && box.top >= filter_top && box.bottom < heading.top && p.columns(p.grid(owner)) == 20) {
            if (c.u16(at + 0x70) == ink::dim)
                out.fill(box, rgb(23, 39, 58), 4);
            else if (p.value(at) < 11)
                out.fill(box, rgb(16, 60, 65), 4);
            else
                out.fill(box, rgb(21, 46, 79), 4);
        }
    }
}
} // namespace
bool paint_club_squad(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    if (!display || !adaptive_screen_enabled(builder) || adaptive_club_section(s) != 1) return false;
    const auto manager = c.toc(-0x7bb0);
    if (c.u32(manager + 0x24) != display) return false;
    const auto history = c.u32(manager + 0x10);
    if (!c.u32(history) || c.u32(c.u32(history)) != builder) return false;
    const Page p{{c, display}, history};
    const auto count = ui::control_count(p);
    if (p.setting(11) >= ui::grid_count(p) || p.rows(p.body()) > 30 || !p.rows(p.body())) return false;
    if (!count || p.action(p.control(count - 1)) != filter_action || p.owner(p.control(count - 1)) != -1) return false;
    const auto pixels = c.toc(-0x3564);
    const auto stride = c.u16(c.r(2) - 0x3566);
    if (!pixels || stride < canvas.width * 2) return false;
    Backdrop out(canvas);
    background(out, p, canvas);
    out.publish(s, pixels, stride);
    return true;
}
} // namespace cm::aot

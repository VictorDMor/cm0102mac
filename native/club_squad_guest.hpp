#pragma once
#include "club_squad_layout.hpp"
#include "ui_kit_screen.hpp"
#include <string>
#include <string_view>

// Presentation-only bindings for CLUB_SCREENS. Settings and action ids
// are the builder's. The monitor still consumes its own control indices.
namespace cm::aot::ui::squad {
using Address = std::uint32_t;
constexpr std::uint32_t builder = 0x1001e2b0, view_action = 7, filter_action = 8, sort_action = 12;
constexpr std::uint32_t traditional = 1, selection = 0x1000, reverse = 0x1000000;
constexpr std::uint32_t name = 4, position = 8, nationality = 0x2000, age = 0x4000, condition = 0x200;
constexpr std::uint16_t rgb(int r, int g, int b) {
    return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
}
namespace ink {
inline constexpr auto text = rgb(242, 248, 255), muted = rgb(176, 199, 226), mint = rgb(100, 241, 205),
                      gold = rgb(255, 211, 100), blue = rgb(124, 193, 255), night = rgb(8, 26, 48),
                      dim = rgb(129, 152, 177);
}

struct Page : GuestScreen {
    Address history;
    Address setting(unsigned slot) const { return c.u32(history + 0x14 + slot * 8); }
    Address body() const { return grid(setting(11)); }
    Address cell(Address area, unsigned slot) const { return control(c.u16(area + 0x212 + slot * 2)); }
    unsigned size(Address area) const { return c.u16(area + 0xb74); }
    Address action(Address at) const { return c.u32(at + 8); }
    Address value(Address at) const { return c.u32(at + 0x48); }
    int owner(Address at) const { return c.i16(at + 0x72); }
    int parent(Address area) const { return c.i16(area + 0x20e); }
    bool valid_owner(int id) const { return id >= 0 && unsigned(id) < ui::grid_count(*this); }
    bool valid_cells(Address area, unsigned index, unsigned controls) const {
        const auto n = size(area);
        if (n > controls) return false;
        for (unsigned i = 0; i < n; ++i) {
            const auto id = c.u16(area + 0x212 + 2 * i);
            if (id >= controls || owner(control(id)) != int(index)) return false;
        }
        return true;
    }
    bool profile(Address at) const { return action(at) == 0x7d7 || action(at) == 0x7dc; }
    bool sorted_by(Address at) const {
        const auto primary = setting(8) & ~reverse;
        switch (action(at)) {
        case sort_action:
            return value(at) == primary;
        case 13:
            return primary == 0x400 && value(at) == setting(25); // statistics
        case 14:
            return primary == 0x800 && value(at) == setting(26); // attributes
        default:
            return false;
        }
    }
    bool split() const { return (setting(7) & ~0x40u) == traditional; }
    template <class Visit> void cells(Address area, Visit visit) const {
        for (unsigned i = 0, n = size(area); i < n; ++i) visit(cell(area, i));
    }
};
} // namespace cm::aot::ui::squad

#include "ui_kit_screen.hpp"
#include <cstdio>
#include <cstdlib>

namespace cm::aot::ui {
namespace {
thread_local DeclineRecord latest{};
thread_local LayoutTiming timing{};
}

unsigned grid_count(const GuestScreen& screen) { return std::min<unsigned>(250, screen.c.u16(screen.display + 0x129da4)); }
unsigned control_count(const GuestScreen& screen) { return std::min<unsigned>(1200, screen.c.u16(screen.display + 0x129da6)); }

Decline bind_grids(const GuestScreen& screen, std::span<const GridSlot> slots, std::span<int> found) {
    for (auto& f : found) f = -1;
    const unsigned grids = grid_count(screen);
    for (unsigned i = 0; i < grids; ++i) {
        const auto grid = screen.grid(i);
        const auto box = screen.rect(grid);
        const unsigned columns = screen.columns(grid), rows = screen.rows(grid);
        for (std::size_t k = 0; k < slots.size() && k < found.size(); ++k) {
            const auto& slot = slots[k];
            if (box != slot.classic || columns < slot.min_columns || columns > slot.max_columns || (slot.rows && rows != slot.rows)) continue;
            if (found[k] >= 0) return {"ambiguous", slot.name};
            found[k] = int(i);
        }
    }
    for (std::size_t k = 0; k < slots.size() && k < found.size(); ++k)
        if (found[k] < 0) return {"missing", slots[k].name};
    return {};
}

Decline bind_standalone(const GuestScreen& screen, std::span<const ScreenRect> kept) {
    const unsigned controls = control_count(screen);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (screen.c.i16(at + 0x72) >= 0) continue;
        const auto box = screen.rect(at + 0x10);
        if (box == ScreenRect{0, 0, 0, 0}) continue;
        bool known = false;
        for (const auto& keep : kept) known |= box == keep;
        // The career menu column on the left (x < 110) belongs to the shell, whatever its height.
        if (!known && box.right > token::content_left) return {"unknown control", "standalone"};
    }
    return {};
}

bool decoration(const GuestScreen& screen, std::uint32_t control) {
    return !screen.c.u32(control + 8) && !screen.c.u8(control + 0x78);
}

void note_decline(std::string_view screen, Decline decline) {
    latest = {screen, decline.reason, decline.slot};
    static const bool log = std::getenv("CM_UI_DECLINES") != nullptr;
    if (log) std::fprintf(stderr, "New Screens: %.*s declined (%.*s: %.*s)\n", int(screen.size()), screen.data(),
                          int(decline.slot.size()), decline.slot.data(), int(decline.reason.size()), decline.reason.data());
}
DeclineRecord last_decline() { return latest; }
void clear_last_decline() { latest = {}; }

Commit::Commit(State& s, guest::Cpu& cpu, const GuestScreen& display)
    : preserve_(s), c(cpu), screen(display) {
    c.set(1, c.sp() - 0x400);
}

void Commit::place(std::uint32_t control, ScreenRect box) const {
    const auto old = screen.rect(control + 0x10);
    const bool mirrored = c.i32(control + 0x28) == old.left && c.i32(control + 0x2c) == old.right;
    screen.write(control + 0x10, box);
    if (mirrored) { c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right); }
}

void Commit::move(std::uint32_t control, ScreenRect box) const {
    screen.write(control + 0x10, box);
    c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right);
    c.put32(control + 0x30, box.top); c.put32(control + 0x34, box.bottom);
}

void Commit::bounds(std::uint32_t control, ScreenRect box) const {
    if (c.i32(control + 0x28) && c.i32(control + 0x2c)) { c.put32(control + 0x28, box.left); c.put32(control + 0x2c, box.right); }
    if (c.i32(control + 0x30) && c.i32(control + 0x34)) { c.put32(control + 0x30, box.top); c.put32(control + 0x34, box.bottom); }
}

void Commit::grid(std::uint32_t grid, ScreenRect box, bool equal_columns) const {
    if (equal_columns)
        for (unsigned column = 0; column < screen.columns(grid); ++column) c.put8(grid + 0xbb2 + column, 1);
    screen.write(grid, box);
    screen.measure(grid);
    screen.publish(grid);
}

void Commit::rows(std::uint32_t area, ScreenRect box, unsigned count, std::optional<UsedRows> used) const {
    const auto scroll = c.u32(area + 0x1fc);
    const unsigned built = screen.rows(area);
    screen.set_rows(area, count);
    if (count > built) screen.show_rows(area, int(built), int(count));
    if (used) { c.put32(area + 0x10, used->first); c.put32(area + 0x14, used->last); }
    // 0x107145f0 reads the last used row and the row count and writes only the scroll position, which is put back.
    screen.resize_rows(area);
    c.put32(area + 0x1fc, scroll);
    grid(area, box);
}

void place_row(const GuestScreen& screen, unsigned grid_index, const ButtonRow& row, unsigned controls) {
    auto& c = screen.c;
    const auto grid_at = screen.grid(grid_index);
    for (unsigned column = 0; column < screen.columns(grid_at); ++column) c.put8(grid_at + 0xbb2 + column, 1);
    screen.write(grid_at, row.trailing);
    screen.measure(grid_at);
    screen.publish(grid_at);
    for (unsigned i = 0; i < controls; ++i) {
        const auto at = screen.control(i);
        if (c.i16(at + 0x72) != int(grid_index)) continue;
        const auto box = screen.rect(at + 0x10);
        if (box.left == box.right || decoration(screen, at)) continue;
        // Bounds measured for the classic cell may lie wholly outside the new one: the label is centred in its cell.
        if (c.i32(at + 0x28) && c.i32(at + 0x2c)) { c.put32(at + 0x28, box.left); c.put32(at + 0x2c, box.right); }
    }
}

void Commit::button_row(unsigned grid_index, const ButtonRow& row, unsigned controls) const {
    place_row(screen, grid_index, row, controls);
}
}

namespace cm::aot::ui {
LayoutTiming last_timing() { return timing; }
Stopwatch::~Stopwatch() {
    const auto end = std::chrono::steady_clock::now();
    const bool committed = committed_ != std::chrono::steady_clock::time_point{};
    timing.kit_us = std::chrono::duration<double, std::micro>((committed ? committed_ : end) - begin_).count();
    timing.commit_us = committed ? std::chrono::duration<double, std::micro>(end - committed_).count() : 0;
}
}

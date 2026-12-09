#pragma once
#include "guest_screen.hpp"
#include "gui_guest_scope.hpp"
#include "ui_kit.hpp"
#include <chrono>
#include <optional>
#include <span>
#include <string_view>

// The kit's guest-facing layers (docs/new-screens-framework.md, section 2). Binding is read-only: it matches a skeleton's
// slots against the display's grids and controls and either fills them or returns a `Decline`. Commit writes: it opens the
// guest scope that restores registers and stack, and only its methods write rectangles, text bounds, flags and rows.
// A screen therefore reads: bind, compute the geometry, `problem()`, and only then construct the `Commit`.
namespace cm::aot::ui {
struct Decline {
    std::string_view reason, slot;
    explicit operator bool() const { return !reason.empty(); }
};
// A grid the skeleton expects, found by its classic rectangle and column range (and rows, 0 for any).
struct GridSlot {
    std::string_view name;
    ScreenRect classic;
    unsigned min_columns = 1, max_columns = 1, rows = 0;
};
unsigned grid_count(const GuestScreen&);
unsigned control_count(const GuestScreen&);
// found[i] receives the index of the grid for slots[i]. Two grids for one slot or no grid for it is a decline.
Decline bind_grids(const GuestScreen&, std::span<const GridSlot> slots, std::span<int> found);
// Every control owned by no grid must sit at one of the kept rectangles (title, subtitle, intro), in the career menu's
// column (right edge at most 110) or have none; an unknown one means the builder is not the shape the skeleton was written for.
Decline bind_standalone(const GuestScreen&, std::span<const ScreenRect> kept);
// Declines are logged (stderr with CM_UI_DECLINES=1) and the latest one is kept for the checker.
void note_decline(std::string_view screen, Decline);
// A control's explicit text bounds (zero on an axis AutoGrid fills from the cell).
inline ScreenRect text_bounds(const GuestScreen& screen, std::uint32_t control) {
    return {screen.c.i32(control + 0x28), screen.c.i32(control + 0x30), screen.c.i32(control + 0x2c), screen.c.i32(control + 0x34)};
}
// A control that draws but neither acts nor says anything: a form's pitch stripes and lines.
bool decoration(const GuestScreen&, std::uint32_t control);
struct DeclineRecord { std::string_view screen, reason, slot; };
DeclineRecord last_decline();
void clear_last_decline();

// What one layout pass cost, for the checker: the kit's own part (binding, geometry, validation) and the commit (which is
// mostly AutoGrid's measure and publish, original routines run once per grid). Filled by `Stopwatch`.
struct LayoutTiming { double kit_us = 0, commit_us = 0; };
LayoutTiming last_timing();
class Stopwatch {
    std::chrono::steady_clock::time_point begin_, committed_{};
public:
    Stopwatch() : begin_(std::chrono::steady_clock::now()) {}
    void commit_starts() { committed_ = std::chrono::steady_clock::now(); }
    ~Stopwatch();
};

// The kit's button row on a footer grid (equal columns flagged, the trailing group's rectangle, measure, publish, then each
// button's explicit text bounds across its own cell; decorations untouched), for a pass that already holds the guest scope.
// `Commit::button_row` is the same for passes on the kit's commit.
void place_row(const GuestScreen&, unsigned grid_index, const ButtonRow&, unsigned controls);

// The commit point. Constructing it saves the guest's registers and stack and makes room below the stack pointer, as the
// layouts do; the destructor restores them. Nothing here can fail.
class Commit {
    GuiGuestScope preserve_;
public:
    guest::Cpu& c;
    const GuestScreen& screen;
    Commit(State&, guest::Cpu&, const GuestScreen&);
    // A standalone control's rectangle; its text bounds follow when they mirrored the old rectangle.
    void place(std::uint32_t control, ScreenRect box) const;
    // A standalone control moved with its text: the rectangle and all four text bounds.
    void move(std::uint32_t control, ScreenRect box) const;
    // Explicit text bounds, axis by axis. An axis the builder left at zero (AutoGrid's sentinel for "the cell's") stays zero.
    void bounds(std::uint32_t control, ScreenRect box) const;
    // A grid's rectangle, then AutoGrid's own measure and publish.
    void grid(std::uint32_t grid, ScreenRect box, bool equal_columns = false) const;
    // A grid given `count` rows: rows past the builder's are shown (they start hidden), the used-row marks written when given
    // (+0x10 first, +0x14 last; the row table's rebuild leaves them alone), the scroll position kept through the rebuild,
    // then the rectangle, measure and publish.
    struct UsedRows { unsigned first, last; };
    void rows(std::uint32_t grid, ScreenRect box, unsigned count, std::optional<UsedRows> used) const;
    // The used-row marks the builder left, to keep through `rows`.
    UsedRows used_rows(std::uint32_t grid) const { return {c.u32(grid + 0x10), c.u32(grid + 0x14)}; }
    // A footer: equal columns flagged, the group's rectangle, measure and publish, then every button whose text has
    // explicit bounds drawn across its own cell (the hit rectangle and the drawn text must agree). Decorations (no action,
    // no text: the pitch lines forms draw on their footer grid) keep their bounds. `controls` is the display's control count.
    void button_row(unsigned grid_index, const ButtonRow&, unsigned controls) const;
};
}

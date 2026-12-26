#pragma once
// GAME.CPP: the records, globals and shared pieces its routines read (game_unit.hpp has the routines). Field meanings come
// from how this module and its callers use them; "(inferred)" marks a name no reader has confirmed. The person record is the
// game database's (database_detail.hpp).
#include "compat/officials_manager/access.hpp"
#include "database_detail.hpp"
#include "fix_man.hpp"
#include "game_unit.hpp"
#include "guest_fpu.hpp"
#include <array>
#include <cstdint>
#include <initializer_list>

namespace cm::aot::game_unit {
using guest::Fpu;
using guest::Frame;

// TOC slots (`lwz rX,slot(r2)`, `c.toc(slot)`): a slot holds the address of the variable.
namespace toc {
inline constexpr std::int32_t
    fixture_queue = -0x7420,       // cell: the day's fixture queue (human_manager_schedule.cpp, adaptive_gui.cpp)
    club_count = -0x7b50,          // cell: how many clubs the club table has
    competitions = -0x7b5c,        // cell: the competition objects, one pointer per competition id
    competition_count = -0x7b60,   // cell: how many ids that table has
    contract_manager = -0x7b7c,    // cell: the contract manager's object (0x10082f90's first argument)
    game_date = -0x7b80,           // the game's current date: halfword day +0, unsigned halfword year +2 (the slot holds its address)
    people_count = -0x7be4,        // cell: how many people there are (the last 16 are the human managers)
    people = -0x7be0,              // cell: the 0x70-byte person records
    clubs = -0x7be8,               // cell: the 0x248-byte club rows
    humans = -0x7a54,              // cell: the human manager object (human_manager::away's first argument)
    fixture_manager = -0x7a60,     // cell: the fixture manager (FIX_MAN.CPP)
    news_queue = -0x7bf0,          // cell: the news queue
    manager_screen = -0x7bb0,      // the screen manager's object (the slot holds its address; 0x1073c730's argument)
    message_buffer = -0x7ba8,      // the shared message buffer an assertion report formats into
    constants = -0x54f4,           // the unit's doubles (the slot holds the table's address)
    pool = -0x54ec,                // the unit's strings
    screen_busy = -0x744c,         // the address of a byte: nonzero while a screen is up (inferred from 0x1011b330)
    month_starts = -0x7460,        // the table of halfwords: the day that starts each month (0x10131520)
    ranking_count = -0x7b04,       // cell: how many 0x128-byte ranking rows there are
    ranking_rows = -0x7b98,        // cell: the ranking rows
    ranking_order = -0x7464,       // the descriptor the ranking rows are sorted by
    skip_flag = -0x7bac,           // the address of a byte: nonzero once the player asked to skip (0x101317c0 waits while it is 0); an assertion report clears it
    window_width = -0x746c, window_height = -0x7470,  // cells: the display's size
    sound_player = -0x7468,        // cell: the sound player (null: no sound)
    rng_salt = -0x7b90,            // cell: the pool's salt word (the last refill's value)
    rng_start = -0x7b8c,           // the pool's first sample (the slot holds the address itself, not a cell)
    rng_end = -0x7b88,             // cell: the address of the pool's last sample
    rng_cursor = -0x7b84;          // cell: the address of the sample the next draw reads
}

// Routines of other units this one calls through the dispatcher, and the address after each original `bl` (the callee's
// saved link register; the match engine's adapter identifies its caller by it).
namespace callee {
inline constexpr std::uint32_t advance_watched = 0x101ccdb0;
}
namespace call_site {
inline constexpr std::uint32_t advance_watched = 0x10131df8;
}

// The frame of 0x10131dd0 (`stwu r1,-0x40(r1)`): the stack pointer its callee runs on.
inline constexpr std::uint32_t watched_frame_size = 0x40;

// An object with a table of person pointers (0x1013ef40): 0x32 slots from +0x98 (a null slot is empty).
namespace slot_table {
inline constexpr std::uint32_t first = 0x98, count = 0x32;
}

// Records the helpers read (offsets from how the routines use them; "(inferred)" where only the use is known).
namespace person_row {
inline constexpr std::uint32_t size = 0x70, link = 0x20 /* word, nonzero for a person with a club link (inferred) */, club = 0x24,
                               human_state = 0x6b /* byte: nonzero for a human manager in play (inferred) */;
}
// The last 16 people of the table are the human managers.
inline constexpr std::uint32_t human_count = 0x10;
namespace club_row {
inline constexpr std::uint32_t size = 0x248,
                               competition = 0x30,   // pointer to the word holding the club's competition id (null: none)
                               captain = 0x90, vice_captain = 0x94,  // the persons the 50 squad slots at +0x98 may hold (inferred)
                               reputation = 0x1ec;   // signed halfword
}
// A competition object (comp_detail.hpp's competition:: has the rest).
namespace competition_object {
inline constexpr std::uint32_t record = 0x04,        // the competition's database record: its +0 is the id
                               stats = 0x08,         // the statistics object (COMP_STATS.CPP)
                               next = 0x20,          // the id of the next competition in a chain, -1: none
                               club_count = 0x3e,    // signed halfword
                               entries = 0xb0;       // 0x44-byte rows
inline constexpr std::uint32_t entry_size = 0x44, entry_marker = 0x14 /* signed byte */;
// The vtable slot of the per-competition notification 0x1011b680 sends.
inline constexpr std::uint32_t notify_slot = 0x1c;
}
// A club's row of a competition's statistics (0x10459b50(stats, club)).
namespace stats_row {
inline constexpr std::uint32_t games = 0x04 /* unsigned byte */, first_mark = 0x75, second_mark = 0x76, third_mark = 0x77, fourth_mark = 0x78;
}
// A row of the 0x128-byte ranking table 0x10131520 maintains: six doubles (the history from +8, the newest at +0x30), the
// halfword at +0xac and the byte at +0x121.
namespace ranking_row {
inline constexpr std::uint32_t size = 0x128, oldest = 0x00, history = 0x08, newest = 0x30, points = 0xac /* signed halfword */,
                               months = 0x121 /* signed byte: how many of the 12 months the row has */;
}

// The prologue's `stw r0,8(r1)`: the saved link register in the caller's frame. A routine that can call a generated
// dependency writes it first, as the original does, so that the production proof (a run with no generated instruction
// budget) sees the C++ routine entered and framed when the dependency stops. Its bytes are the callee's part of the
// caller's frame, free under the native contract; no reader reads them (tools/stack_contract.py module GAME.CPP).
inline void save_link(Cpu& c) { c.put32(c.sp() + 8, c.lr()); }

// The non-volatile registers (r13-r31) as the original holds them at each call. A routine keeps its variables in native locals
// but a callee saves these registers, and the replay compares them at every import a callee reaches, so before a call the
// routine writes the registers its original has changed to what the original holds there (tools/call_registers.py ENTRY
// lists the definitions). The values start as the caller's and change where the original's own instructions change them.
class Kept {
public:
    explicit Kept(Cpu& cpu) : c(cpu) { for (unsigned n = first; n <= 31; ++n) value[n - first] = cpu.r(n); }
    std::uint32_t& operator[](unsigned n) { return value[n - first]; }
    void sync() { for (unsigned n = first; n <= 31; ++n) c.set(n, value[n - first]); }
    // The registers as the guest holds them now (after generated code ran with them).
    void reload() { for (unsigned n = first; n <= 31; ++n) value[n - first] = c.r(n); }
private:
    static constexpr unsigned first = 13;
    Cpu& c;
    std::array<std::uint32_t, 32 - first> value{};
};

// The value of the variable a TOC slot names (`lwz rX,slot(r2); lwz rX,0(rX)`).
inline std::uint32_t cell(Cpu& c, std::int32_t slot) { return c.u32(c.toc(slot)); }

// `bl target` with the arguments in r3...: runs the callee (its owner or its generated body, through the dispatcher, as the
// original's call at `back` does) and returns its r3. The caller's frame keeps the link register; this restores it.
inline std::uint32_t invoke(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    const auto link = c.lr();
    c.call(target, back);
    c.set_lr(link);
    return c.r(3);
}
inline void clear_official_duties(Cpu& c, Kept& registers, std::uint32_t back) {
    const auto manager = officials_manager::current(c);
    registers.sync();
    const auto link = c.lr();
    officials_manager::begin_day(c, manager, back);
    c.set_lr(link);
}
// The arguments of a `bl` to a routine rewritten in C++ that this one calls directly (typed): r3... set as the original
// sets them, and the link register as the call leaves it.
inline void enter(Cpu& c, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) {
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.link(back);
}

// The date struct the game keeps: halfword day +0 (signed), halfword year +2 (unsigned), byte +4.
namespace date_layout { inline constexpr std::uint32_t day = 0, year = 2, extra = 4; }

inline std::int32_t sext8(std::uint32_t v) { return std::int32_t(std::int8_t(v & 0xff)); }
inline std::int32_t sext16(std::uint32_t v) { return std::int32_t(std::int16_t(v & 0xffff)); }

// `a` before `b`: the years (unsigned), then the days (signed). The compiler's xor/shift/and form of the day test is a signed `<`.
inline bool date_before(Cpu& c, std::uint32_t a, std::uint32_t b) {
    const auto year_a = c.u16(a + date_layout::year), year_b = c.u16(b + date_layout::year);
    if (year_a != year_b) return year_a < year_b;
    return sext16(c.u16(a + date_layout::day)) < sext16(c.u16(b + date_layout::day));
}
// `a` and `b` hold the same day and year.
inline bool date_equal(Cpu& c, std::uint32_t a, std::uint32_t b) {
    return c.u16(a + date_layout::year) == c.u16(b + date_layout::year) && sext16(c.u16(a + date_layout::day)) == sext16(c.u16(b + date_layout::day));
}
}

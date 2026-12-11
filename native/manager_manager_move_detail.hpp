#pragma once
// MANAGER_MANAGER.CPP move block (manager_manager_move.hpp): the cells, record offsets and small helpers its
// routines share. Offsets are the original's, named by the use the code shows. Kept private to the block's files.
#include "guest_abi.hpp"
#include "guest_values.hpp"
#include "manager_manager_detail.hpp"
#include "native_fp.hpp"
#include <bit>
#include <cstdint>
#include <optional>
#include <initializer_list>

namespace cm::aot::manager_manager::move {
using guest::Cpu;

// TOC cells (`lwz rX,slot(r2)`). A "word" cell holds a pointer to the value; a "record" cell holds the record's
// own address.
namespace cell {
constexpr std::int32_t clubs_pool = -0x5368;                      // the module's text pool (assert strings)
constexpr std::int32_t floats = -0x5370, doubles = -0x536c;       // the unit's float and double pools
constexpr std::int32_t leagues = -0x7b5c;                         // word: table of the league/competition objects
constexpr std::int32_t today = -0x7b80, event_date = -0x7a9c;     // record: a date {day i16, year u16, byte}
constexpr std::int32_t news_desk = -0x7bf0;                       // word: the news desk
constexpr std::int32_t people = -0x7be0, people_count = -0x7be4;  // word: person table (0x70 each), count
constexpr std::int32_t object = -0x7b7c;                          // word: the module object of the callees
constexpr std::int32_t links = -0x7a6c, deals = -0x7b48, tactics = -0x7b40, watch = -0x7ba4;
constexpr std::int32_t standing = -0x7ab8;                        // word: the object of 0x10103510
constexpr std::int32_t regions = -0x7a64, region_rules = -0x7a48; // word: objects of 0x102b7450 and 0x104b7e30
constexpr std::int32_t round_cell = -0x7a2c, competitions = -0x7bbc, tier_cell = -0x7650;
constexpr std::int32_t hire_a = -0x7b1c, hire_b = -0x7a7c;        // word: objects of 0x1030f950 and 0x103d2860
constexpr std::int32_t success = -0x7bac, message = -0x7ba8;      // the assert's flag and text buffer
}
namespace pool {  // doubles at cell::doubles
constexpr std::uint32_t scale_a = 0x00, record = 0x08, scale_b = 0x20, bias = 0x38, scale_c = 0x48, scale_d = 0x70,
                        slope = 0x1a8, offset_a = 0x2a8, offset_b = 0x2b0;
}
namespace fpool {  // floats at cell::floats
constexpr std::uint32_t marker = 4, fallback = 8, floor_ = 0xc, scale = 0x10, high = 0x14, low = 0x18;
}
namespace person {  // 0x70 bytes
constexpr std::uint32_t size = 0x70, id = 0, home = 0xc, post_a = 0x14, post_b = 0x18, staff = 0x1c, side_club = 0x20,
                        job_club = 0x24, name_a = 0x28, name_b = 0x2c, name_c = 0x30, side_since = 0x3c, job_since = 0x4c,
                        side_status = 0x60, status = 0x62, level = 0x65, flag = 0x6b;
}
namespace staff {  // the person's record at +0x1c
constexpr std::uint32_t a = 0x28, b = 0x2a, c = 0x2c, skill = 0x3d;
}
namespace club {  // 0x248 bytes
constexpr std::uint32_t size = 0x248, id = 0, region = 0x2c, league = 0x30, rival = 0x34, round = 0x14, staff_person = 0x80,
                        manager = 0x90, applicants = 0x98, reputation = 0x1ec;
}
namespace region {  // the club's region record
constexpr std::uint32_t tier = 0x68, flags = 0x120;
}
namespace row {  // the club's row in the table at the object (0x4c bytes)
constexpr std::uint32_t size = 0x4c, b0 = 0, b1 = 1, b2 = 2, b3 = 3, b4 = 4, b5 = 5, rating_a = 6, rating_b = 8,
                        rating_c = 0xa, rating_d = 0xc, flags = 0xe, c10 = 0x10, c12 = 0x12, c14 = 0x14, c16 = 0x16,
                        date = 0x20, w28 = 0x28, level = 0x2c, product = 0x30, factor = 0x38, b40 = 0x40;
constexpr std::uint8_t human = 0x80;  // b2
}
namespace league {  // the league object (a competition: 0x6c bytes in the table at cell::competitions)
constexpr std::uint32_t owner = 8, size = 0x3e, low = 0xc0, high = 0xc1, margin = 0xc3, rating = 0x18;
constexpr std::uint32_t method_category = 0x7c, method_form = 0x78, method_ask = 0xa0, method_rank = 0xa4;
}
namespace rule {  // the record 0x10459b50 answers (a club's standing in its league)
constexpr std::uint32_t base = 0x75, step = 0x76, low = 0x77, high = 0x78;
}
namespace glue {
constexpr std::uint32_t virtual_call = 0x10781320;  // `bl` through the function descriptor in r12
}

inline std::int8_t i8(std::uint32_t v) { return std::int8_t(v); }
inline std::uint32_t sext16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

inline std::uint32_t out(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
    unsigned n = 3;
    for (const auto value : args) c.set(n++, value);
    c.call(target, back);
    return c.r(3);
}

// The call through the pointer glue to a virtual method of a league object (r12 = the method's descriptor, r3 =
// the object, r4 = `second`); the original reloads r2 from the slot the glue saved it in (frame + 0x14).
// `third` is r5 where the original still holds a live value there (the row, for the rank method, whose
// implementations read it); otherwise the register is left as the caller had it.
inline std::uint32_t league_method(Cpu& c, const guest::Frame& frame, std::uint32_t league, std::uint32_t slot,
                                   std::uint32_t second, std::uint32_t back, std::optional<std::uint32_t> third = {}) {
    c.set({{3, league}, {4, second}, {12, c.u32(c.u32(league) + slot)}});
    if (third) c.set(5, *third);
    c.call(glue::virtual_call, back);
    c.set(2, c.u32(frame.at(0x14)));
    return c.r(3);
}

// The assertion report as report_assertion does it, with the message buffer and the success flag's address taken
// before, as the original holds them in registers: the report's calls leave r2 unusable (an unwritten frame slot
// reloads it as 0), so the original reads no TOC slot after them.
inline void assertion(Cpu& c, const guest::Assertion& a, std::uint32_t message, std::uint32_t success) {
    c.set({{3, a.file}, {4, 0}, {5, 0}, {6, a.name}, {7, a.extension}});
    c.call(0x10739890, a.at + 4);
    c.call(0x10768810, a.at + 8);
    c.set({{5, c.r(3)}, {3, message}, {4, a.format}, {6, a.name}, {7, a.extension}, {8, a.line}});
    c.call(0x1077b720, a.at + 0x24);
    c.set({{4, message}, {3, a.title}, {5, 0}});
    c.call(0x10769b60, a.at + 0x34);
    c.put8(success, 0);
}

// The news writers copy the event date's 8 bytes into their frame (at +0x38) before testing it.
inline void copy_event_date(Cpu& c, const guest::Frame& frame) {
    const auto date = c.toc(cell::event_date);
    c.put32(frame.at(0x38), c.u32(date));
    c.put32(frame.at(0x3c), c.u32(date + 4));
}

// The event date (cell::event_date) against today's, the way the original tests it: the halfword at +2 unsigned
// first, then, when they are equal, the one at +0 by the xor/shift sequence (a signed "greater").
inline bool event_after_today(const Cpu& c) {
    const auto other = c.toc(cell::event_date), today = c.toc(cell::today);
    const auto other_year = c.u16(other + 2), today_year = c.u16(today + 2);
    if (other_year > today_year) return true;
    if (other_year < today_year) return false;
    const auto a = std::uint32_t(std::int32_t(c.i16(other))), b = std::uint32_t(std::int32_t(c.i16(today)));
    const auto x = a ^ b;
    const auto r = std::uint32_t(std::int32_t(x) >> 1) - (x & a);
    return (r >> 31) != 0;
}

// An integer as the original's int-to-double idiom holds it before the bias is taken off: the high word 0x43300000
// and the integer with its sign bit flipped.
inline double widened(std::int32_t x) {
    return std::bit_cast<double>((std::uint64_t(0x43300000) << 32) | (std::uint32_t(x) ^ 0x80000000u));
}

// The module's draw table, inlined all over these routines: one step, then the halfword it points at plus the
// base. `back` is the address after the `bl` of the redraw at that site.
class Draws {
public:
    explicit Draws(Cpu& c) : c(c), t(draw_table::cells(c)) {}
    std::int32_t next(std::uint32_t back) {
        const auto cursor = c.u32(t.cursor_cell) + 2;
        c.put32(t.cursor_cell, cursor);
        if (cursor > c.u32(t.last_cell)) {
            c.put32(t.cursor_cell, t.first);
            c.call(draw_table::redraw, back);
            c.put32(t.base_cell, c.r(3) & 0xffff);
        }
        return std::int32_t(c.u16(c.u32(t.cursor_cell)) + c.u32(t.base_cell));
    }
    // The draw, modulo a positive constant.
    std::int32_t below(std::int32_t n, std::uint32_t back) { return remainder(next(back), n); }
    const draw_table::Table& table() const { return t; }

private:
    Cpu& c;
    draw_table::Table t;
};

// The 8-byte record appended to the object's list at +4 (the original builds it in its frame and 0x10738d10
// copies it whole): bytes {kind, detail}, two bytes the frame holds from before, then the club's id word.
inline void append_record(Cpu& c, std::uint32_t at, std::uint32_t object, std::uint32_t club, std::uint32_t kind,
                          std::uint32_t detail, std::uint32_t back) {
    c.put8(at, kind);
    c.put8(at + 1, detail);
    c.put32(at + 4, c.u32(club));
    out(c, 0x10738d10, back, {c.u32(object + 4), at, 8});
}
}

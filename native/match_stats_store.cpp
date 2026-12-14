// MATCH_STATS.CPP, the store: 0x1029e9e0 (after a match), 0x1029eec0 (write a record into the scratch file and its index entry) and
// 0x1029f320 (the bucket), native-first. The record itself is built by match_stats_record.cpp.
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_STATS.CPP`, ref-week): no reader of these routines' bytes, so
// locals are native; each frame keeps the original's size so that the callees' frames (the file layer, MATCH_EVENTS, the record
// build and its sort) fall where the original's do. The assertion reports read the registers the original holds at each site
// (r23, r24, f31 per the register contract): the sites set them as the original has them.
#include "match_stats.hpp"
#include "match_stats_detail.hpp"
#include "guest_values.hpp"

namespace cm::aot::match_stats {
namespace {
using guest::Frame;
using namespace detail;

// Cells of the global state the bucket reads.
namespace global {
inline constexpr std::int32_t human_competition = -0x7aa8,  // a cell holding the address of the competition id of the human club's match
    manager_ids = -0x7be4,                                  // a cell holding the address of the first id above the human managers' range
    flagged_run = -0x642c;                                  // a cell holding the address of the byte that, with the record's kind byte, answers 3
inline constexpr std::uint32_t manager_flag = 0x6b, manager_slot = 0x90, rating_half = 0x1ec;  // a club's manager pointer; the manager's live flag; the club's rating
inline constexpr std::uint32_t record_field = 0x18;  // the fixture's competition record: a halfword whose low byte the kinds 0, 2, 3, 4, 7 and 10+ read
}
}

// ---- 0x1029f320 --------------------------------------------------------------------------------------------------------------
std::int8_t bucket(Cpu& c, std::uint32_t, std::uint32_t fixture_at, std::uint32_t record_at) {
    Frame frame(c, 0x1029f320, 0x40, {.first_gpr = 31});
    // A club has a live human manager when its manager slot holds a record whose id lies in the sixteen below the cell's bound
    // and whose live flag is set.
    // The callers read r6..r8 after the call (their seek reaches an import), so the registers the original loads are kept: r6 the cell, then
    // the bound; r7 the bound then the second manager's id; r8 the first manager's id.
    const auto bound_cell = c.toc(global::manager_ids);
    c.set(6, bound_cell);
    const auto human = [&](std::uint32_t club_at, bool second) {
        const auto manager = c.u32(c.u32(fixture_at + club_at) + global::manager_slot);
        if (manager == 0) return false;
        const auto bound = c.i32(bound_cell);
        const auto id = c.i32(manager);
        if (second) c.set({{6, std::uint32_t(bound)}, {7, std::uint32_t(id)}});
        else c.set({{7, std::uint32_t(bound)}, {8, std::uint32_t(id)}});
        return !(id < std::int32_t(std::uint32_t(bound) - 0x10) || id >= bound || c.i8(manager + global::manager_flag) == 0);
    };
    if (human(fixture::first_club, false) || human(fixture::second_club, true)) return 0;
    if (c.i8(record_at + record::kind) != 0 && c.i8(c.toc(global::flagged_run)) != 0) return 3;
    if (c.i8(fixture_at + fixture::played) == 0) return std::int8_t((c.i8(fixture_at + fixture::kind) == 1) + 2);
    c.set(3, c.u32(fixture_at + fixture::first_club));
    c.call(routine::database_flag, 0x1029f438);
    if (std::int8_t(c.r(3)) != 0) {
        // The first club's rating decides whether the database's answer keeps the fixture off: twice the rating at 10,000 or more. The original also
        // tests the played byte again (it is not 0 here, and 0x100c7d00 stores nothing but its own frame and, for a null club, the success flag) and the
        // rating itself against 0x157c (a rating of 5,500 or more has twice the rating above 10,000 already): both tests are redundant.
        const std::int32_t rating = c.i16(c.u32(fixture_at + fixture::first_club) + global::rating_half);
        return rating * 2 >= 10000 ? 0 : 2;
    }
    const auto kind = c.i8(fixture_at + fixture::kind);
    // The competition record's rating byte: 3 below 7, 2 up to 13, else 1 (a negative byte counts as 3).
    const auto by_rating = [&] {
        const std::int32_t rating = std::int8_t(c.u16(c.u32(fixture_at + fixture::competition_record) + global::record_field));
        if (rating > 13) return 1;
        return rating < 0 || rating <= 6 ? 3 : 2;
    };
    // The round codes the kinds 6 and 8 test (halfwords at +0x30 and +0x32 of the fixture).
    const auto code_30 = [&] { return std::int32_t(c.i16(fixture_at + fixture::round_code_30)); };
    switch (std::uint32_t(std::int32_t(kind))) {
    case 8: {
        const auto code_32 = std::int32_t(c.i16(fixture_at + fixture::round_code_32));
        if (code_32 >= 0x41f && code_32 < 0x427) return 0;
        const auto code = code_30();
        // 0 for 0x78..0x7c, 0x82..0x87, 0x8c..0x90 and 0x96..0x9b; 1 for the rest.
        if (code >= 0x8c) return code >= 0x96 ? (code >= 0x9c ? 1 : 0) : (code >= 0x91 ? 1 : 0);
        if (code >= 0x82) return code >= 0x88 ? 1 : 0;
        return code >= 0x7d ? 1 : (code >= 0x78 ? 0 : 1);
    }
    case 6: {
        const auto code = code_30();
        if (code < 0x8c) {
            if (code >= 0x82) {
                if (code >= 0x88) return 1;
            } else {
                return code == 0 ? 0 : 1;
            }
        } else if (code >= 0x96) {
            return code >= 0x9c ? 1 : 0;
        } else if (code >= 0x91) {
            return 1;
        }
        // The competition record's halfword (signed): below 0 or up to 12 counts as 1.
        const std::int32_t value = c.i16(c.u32(fixture_at + fixture::competition_record) + global::record_field);
        return value < 0 || value <= 12 ? 1 : 0;
    }
    case 1: return 3;
    case 5: case 9: return 1;
    default: return std::int8_t(by_rating());
    }
}

// ---- 0x1029eec0 --------------------------------------------------------------------------------------------------------------
std::uint32_t store_record(Cpu& c, std::uint32_t index_at, std::uint32_t fixture_at, std::uint32_t record_at, std::uint32_t incidents) {
    Frame frame(c, 0x1029eec0, 0x180, {.first_gpr = 23});
    const auto pool = c.toc(toc::strings);
    // r24 index, r25 fixture, r26 record, r27 the incidents (later the file), r29 the success flag cell, r30 the message buffer, r31 the pool.
    c.set({{24, index_at}, {25, fixture_at}, {26, record_at}, {27, incidents}, {29, c.toc(toc::success_flag)}, {30, c.toc(toc::message_buffer)}, {31, pool}});
    const auto fail = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
        report(c, frame, at, name, extension, line);
        return 0u;
    };
    if (fixture_at == 0) return fail(0x1029ef04, 0x130, 0x68, 0x156);
    if (record_at == 0) return fail(0x1029ef64, 0x110, 0x60, 0x15e);
    if (incidents == 0) return fail(0x1029efc4, 0xf0, 0x58, 0x166);
    // The record's events summary: sixteen bytes cleared, then filled by MATCH_EVENTS for the incident list, with whether either club is
    // a human one.
    c.set({{3, record_at + record::events_summary}, {4, 0}, {5, 0x10}});
    c.call(routine::memory_fill, 0x1029f018);
    c.set(23, 0);
    c.set({{3, c.u32(fixture_at + fixture::first_club)}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
    c.call(routine::human_check, 0x1029f034);
    if (std::int8_t(c.r(3)) == 0) {
        c.set({{3, c.u32(fixture_at + fixture::second_club)}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
        c.call(routine::human_check, 0x1029f054);
        if (std::int8_t(c.r(3)) != 0) c.set(23, 1);
    } else {
        c.set(23, 1);
    }
    c.set({{3, incidents}, {4, record_at + record::events_summary}, {5, std::uint32_t(std::int32_t(std::int8_t(c.r(23))))}});
    c.call_in_place(routine::events_summary, 0x1029f070);
    c.set({{3, pool + text::folder}, {4, pool + text::name}});
    c.call(routine::folder_path, 0x1029f07c);
    c.set(4, pool + text::mode);
    c.call(routine::open_file, 0x1029f084);
    const auto file = c.r(3);
    c.set(27, file);
    if (file == 0) return fail(0x1029f0a0, 0xd0, 0x50, 0x172);
    // The seek to a slot: failing closes the file, reports and returns 0.
    const auto close_and_fail = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line, std::uint32_t closing_back) {
        report(c, frame, at, name, extension, line);
        c.set(3, file);
        c.call(routine::close, closing_back);
        return 0u;
    };
    const auto seek = [&](std::uint32_t slot, std::uint32_t back) {
        c.set({{3, file}, {4, slot * record::size}, {5, 0}});
        c.call(routine::seek, back);
        return c.r(3) == 0;
    };
    auto slot = c.i32(fixture_at + fixture::slot);
    if (slot == -1) {
        // No slot yet: the next one of the fixture's bucket, which then moves on (wrapping at the end of the bucket's quarter).
        guest::enter(c, 0x1029f174, {index_at, fixture_at, record_at});
        const auto picked = bucket(c, index_at, fixture_at, record_at);
        c.set(3, std::uint32_t(std::int32_t(picked)));
        c.set(23, c.r(3));
        // r28 holds the bucket's place among the cursors (index + 4 * bucket); the cursor itself is at +8.
        const auto bucket_at = index_at + 4 * std::uint32_t(std::int32_t(picked));
        const auto cursor_at = bucket_at + index::cursors;
        c.set(28, bucket_at);
        if (!seek(c.u32(cursor_at), 0x1029f198)) return close_and_fail(0x1029f1b4, 0x90, 0x40, 0x18d, 0x1029f1f8);
        slot = c.i32(cursor_at);
        c.put32(fixture_at + fixture::slot, std::uint32_t(slot));
        c.put32(cursor_at, c.u32(cursor_at) + 1);
        const auto capacity = c.i32(index_at + index::capacity);
        const auto limit = (std::int32_t(std::uint32_t(picked + 1) * std::uint32_t(capacity))) / 4;
        if (c.i32(cursor_at) == limit) c.put32(cursor_at, c.u32(cursor_at) - std::uint32_t(capacity / 4));
    } else if (!seek(std::uint32_t(slot), 0x1029f0fc)) {
        return close_and_fail(0x1029f118, 0xb0, 0x48, 0x17f, 0x1029f15c);
    }
    c.set({{3, record_at}, {4, record::size}, {5, 1}, {6, file}});
    c.call(routine::write, 0x1029f25c);
    if (c.r(3) != 1) return close_and_fail(0x1029f278, 0x70, 0x38, 0x1a3, 0x1029f2bc);
    c.set(3, file);
    c.call(routine::close, 0x1029f2cc);
    IndexEntry entry{c, c.u32(index_at + index::entries) + c.u32(fixture_at + fixture::slot) * IndexEntry::size};
    c.put32(entry.at + IndexEntry::first_club, c.u32(fixture_at + fixture::first_club_id));
    c.put32(entry.at + IndexEntry::second_club, c.u32(fixture_at + fixture::second_club_id));
    c.put16(entry.at + IndexEntry::date_b, c.u16(fixture_at + fixture::date_b));
    c.put16(entry.at + IndexEntry::date_a, c.u16(fixture_at + fixture::date_a));
    return 1;
}

// ---- 0x1029e9e0 --------------------------------------------------------------------------------------------------------------
std::uint32_t after_match(Cpu& c, std::uint32_t index_at, std::uint32_t match_at, std::uint32_t record_at) {
    Frame frame(c, 0x1029e9e0, 0xa0, {.first_gpr = 26});
    c.set({{26, index_at}, {27, match_at}, {28, record_at}, {29, c.toc(toc::success_flag)}, {30, c.toc(toc::message_buffer)}, {31, c.toc(toc::strings)}});
    if (match_at == 0) { report(c, frame, 0x1029ea20, 0x68, 0x40, 0xad); return 0; }
    if (record_at == 0) { report(c, frame, 0x1029ea80, 0x48, 0x38, 0xb5); return 0; }
    guest::enter(c, 0x1029eacc, {index_at, match_at, record_at, 0});
    build_record(c, index_at, match_at, record_at, 0);
    const auto fixture_at = c.u32(match_at + match::fixture);
    // A human club's match with the record's kind byte set is not kept in the file.
    if (c.u32(c.toc(global::human_competition)) == c.u32(fixture_at + fixture::competition) && c.i8(record_at + record::kind) != 0) return 1;
    guest::enter(c, 0x1029eb08, {index_at, fixture_at, record_at, c.u32(match_at + match::incidents)});
    store_record(c, index_at, fixture_at, record_at, c.u32(match_at + match::incidents));
    return 1;
}
}

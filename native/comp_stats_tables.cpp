// COMP_STATS.CPP block 4a, the tables other modules' simulation reads (tools/comp_stats_audit.py): the club table and the
// player table of the statistics screens and the nation awards (a copy of the rows with a value, in the statistic's order),
// the copy of a statistic group they share, the classifier of a player's record for the awards, and the walk of the
// competition chain that MANAGER_MANAGER asks for a club. Native-first like blocks 1 to 3: a frame is built where the original
// calls guest code (the sort, the allocator, the statistic values, the virtual calls, the assertion report), with the
// registers it holds there (the callees save them: stack bytes). Nothing here reaches a captured stack reader
// (tools/stack_contract.py module COMP_STATS.CPP) but the 112 ref-week calls of 0x10462870.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include <algorithm>
#include <utility>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
using u32 = std::uint32_t;

constexpr u32 heap_allocate = 0x10775130, copy_bytes = 0x10771110;     // new_block; a leaf byte copy (r3 to, r4 from, r5 count)
constexpr u32 operator_new = 0x10773520, operator_delete = 0x107735a0;  // the fixed row's storage
constexpr u32 virtual_call = 0x10781320;                                // glue: calls the descriptor in r12 (saves r2 at sp+0x14)
constexpr u32 failed_assertion = 0x107755c0;                            // the C library's assert (assertion.hpp)
constexpr std::int32_t awards_people = -0x7b38;                         // cell holding the person records' base for the awards (0x48 bytes each)
constexpr u32 award_record_size = 0x48;
constexpr u32 virtual_applies = 0x88, virtual_fills = 0x8c;             // the competition's two virtuals
constexpr u32 fixed_row_size = 0x7c;
constexpr double one_and_a_half = 1.5;                                  // TOC -0x498c: doubles, +0x30

// A statistic group of 0x14 bytes (a count, its two dates...) of a club row.
constexpr u32 club_groups[] = {0x1c, 0x30, 0x44, 0x58};
// The bytes of a club row (0x6c..0x78) the table copies one by one.
constexpr u32 club_bytes_first = 0x6c, club_bytes_count = 13;
// The player row's copy: (offset, width) in the order the original copies.
struct Field {
    std::uint8_t offset, width;
};
constexpr Field player_fields[] = {{0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0c, 1}, {0x0d, 1}, {0x0e, 1}, {0x0f, 1}, {0x10, 1},
                                   {0x11, 1}, {0x12, 1}, {0x13, 1}, {0x14, 1}, {0x15, 1}, {0x16, 1}, {0x17, 1}, {0x18, 1},
                                   {0x19, 1}, {0x1a, 2}, {0x1c, 1}, {0x1e, 2}, {0x20, 2}, {0x22, 2}, {0x24, 2}, {0x26, 2},
                                   {0x28, 2}, {0x2c, 4}};
void copy_field(Cpu& c, u32 to, u32 from, const Field& field) {
    switch (field.width) {
    case 1: c.put8(to + field.offset, c.u8(from + field.offset)); break;
    case 2: c.put16(to + field.offset, c.u16(from + field.offset)); break;
    default: c.put32(to + field.offset, c.u32(from + field.offset)); break;
    }
}
// The report of a failed allocation (new_block returned 0), then the count 0 and no table.
void no_memory(Cpu& c, const Frame& frame, u32 at, u32 line, u32 count_at, Registers registers) {
    assertion(c, frame, at, 0x40, 0x38, line, registers);
    c.put32(count_at, 0);
}
}

std::uint32_t club_table(Cpu& c, std::uint32_t stats, std::uint32_t kind, std::uint32_t count_at, std::int32_t limit) {
    Frame frame(c, 0x10459db0, 0x80, {.first_gpr = 25});
    // r25 the object, r26 the count's address, r27 the statistic, r28 the limit, r29 the singles, r30 the buffer, r31 the pool.
    const auto hold = [&](u32 limit_word) {
        c.set({{25, stats}, {26, count_at}, {27, kind}, {28, limit_word}, {29, singles(c)}, {30, buffer(c)}, {31, pool(c)}});
    };
    hold(std::uint32_t(limit));
    if (c.u32(stats + stats::club_rows) == 0) {
        c.put32(count_at, 0);
        return 0;
    }
    if (limit < 0) {
        limit = c.i32(stats + stats::club_count);
        hold(std::uint32_t(limit));
    }
    const auto statistic = std::int8_t(kind);
    if (std::int8_t(c.u8(stats + stats::club_sort)) != statistic) {
        c.put8(stats + stats::club_sort, kind);
        set_context(c, stats);
        sort_rows(c, c.u32(stats + stats::club_rows), c.u32(stats + stats::club_count), club_row_size, c.toc(toc::club_order),
                  0x10459e34);
    }
    // At most `limit` rows. Unless the statistic is a count of results (3, 4, 5), the rows without a value (the end of the
    // order) are dropped too.
    auto rows = std::min(limit, c.i32(stats + stats::club_count));
    c.put32(count_at, std::uint32_t(rows));
    if (statistic != 4 && statistic != 5 && statistic != 3) {
        while (c.i32(count_at) > 0) {
            c.link(0x10459ea0);
            if (club_value(c, stats, c.u32(stats + stats::club_rows) + std::uint32_t(c.i32(count_at) - 1) * club_row_size, statistic) != zero) break;
            c.put32(count_at, c.u32(count_at) - 1);
        }
    }
    const auto count = c.i32(count_at);
    if (count == 0) return 0;
    c.set(3, std::uint32_t(count) * club_row_size);
    c.call(heap_allocate, 0x10459ec0);
    const auto block = c.r(3);
    c.set(28, block);
    if (block == 0) {
        no_memory(c, frame, 0x10459edc, 0xd6c, count_at, {});
        return 0;
    }
    for (std::int32_t n = 0; n < c.i32(count_at); ++n) {
        const auto to = block + std::uint32_t(n) * club_row_size, from = c.u32(stats + stats::club_rows) + std::uint32_t(n) * club_row_size;
        c.put32(to, c.u32(from));
        c.put8(to + 4, c.u8(from + 4));
        c.put8(to + 5, c.u8(from + 5));
        c.put32(to + 8, c.u32(from + 8));
        c.set({{27, std::uint32_t(n)}, {28, block}, {29, from}, {30, std::uint32_t(n) * club_row_size}, {31, to}});
        for (const auto [offset, back] : {std::pair<u32, u32>{0x0c, 0x10459f70}, {0x11, 0x10459f80}, {0x16, 0x10459f90}}) {
            c.set({{3, to + offset}, {4, from + offset}, {5, 5}});
            c.call(copy_bytes, back);
        }
        for (const auto group : club_groups) copy_statistic_group(c, to + group, from + group);
        for (u32 byte = 0; byte < club_bytes_count; ++byte) c.put8(to + club_bytes_first + byte, c.u8(from + club_bytes_first + byte));
    }
    return block;
}

void copy_statistic_group(Cpu& c, std::uint32_t to, std::uint32_t from) {
    c.put32(to, c.u32(from));
    c.put16(to + 6, c.u16(from + 6));
    c.put16(to + 4, c.u16(from + 4));
    c.put8(to + 8, c.u8(from + 8));
    c.put16(to + 0xe, c.u16(from + 0xe));
    c.put16(to + 0xc, c.u16(from + 0xc));
    c.put8(to + 0x10, c.u8(from + 0x10));
}

std::uint32_t player_table(Cpu& c, std::uint32_t stats, std::uint32_t kind, std::uint32_t count_at, std::int32_t limit,
                           std::uint32_t mask) {
    Frame frame(c, 0x1045a0a0, 0xa0, {.first_gpr = 19});
    // r20 the object, r21 the statistic, r22 the count's address, r23 the limit, r24 the mask, r28 the singles, r29 the cell of
    // the records, r30 the buffer, r31 the pool; r19, r25-r27 keep the caller's until the copy loop.
    const auto hold = [&] {
        c.set({{20, stats}, {21, kind}, {22, count_at}, {23, std::uint32_t(limit)}, {24, mask}, {28, singles(c)},
               {29, c.toc(awards_people)}, {30, buffer(c)}, {31, pool(c)}});
    };
    hold();
    if (c.u32(stats + stats::player_rows) == 0) {
        c.put32(count_at, 0);
        return 0;
    }
    if (limit < 0) {
        limit = c.i32(stats + stats::player_count);
        hold();
    }
    const auto statistic = std::int8_t(kind);
    if (std::int8_t(c.u8(stats + stats::player_sort)) != statistic) {
        // The player statistic 17 weighs a player against his club's games: the club rows must be by id first.
        if (statistic == 0x11 && std::int8_t(c.u8(stats + stats::club_sort)) != by_id) {
            c.put8(stats + stats::club_sort, std::uint8_t(by_id));
            set_context(c, stats);
            sort_rows(c, c.u32(stats + stats::club_rows), c.u32(stats + stats::club_count), club_row_size, c.toc(toc::club_order),
                      0x1045a148);
        }
        c.put8(stats + stats::player_sort, kind);
        set_context(c, stats);
        sort_rows(c, c.u32(stats + stats::player_rows), c.u32(stats + stats::player_count), player_row_size,
                  c.toc(toc::player_order), 0x1045a164);
    }
    c.put32(count_at, c.u32(stats + stats::player_count));
    while (c.i32(count_at) > 0) {
        c.link(0x1045a1a4);
        const auto last = c.u32(stats + stats::player_rows) + std::uint32_t(c.i32(count_at) - 1) * player_row_size;
        if (player_value(c, stats, last, statistic) != zero) break;
        c.put32(count_at, c.u32(count_at) - 1);
    }
    if (c.i32(count_at) == 0) return 0;
    c.set(3, c.u32(count_at) * player_row_size);
    c.call(heap_allocate, 0x1045a1c4);
    const auto block = c.r(3);
    c.set(27, block);
    if (block == 0) {
        no_memory(c, frame, 0x1045a1e0, 0xdc6, count_at, {});
        return 0;
    }
    // Rows that are no award candidate (a mask not -1 asks the record's class) or have no value stay out, up to `limit`.
    const auto wanted = std::int16_t(mask);
    std::int32_t taken = 0;
    for (std::int32_t n = 0; n < c.i32(count_at) && taken < limit; ++n) {
        const auto from = c.u32(stats + stats::player_rows) + std::uint32_t(n) * player_row_size;
        const auto hold_loop = [&] {
            c.set({{19, std::uint32_t(taken) * player_row_size}, {25, std::uint32_t(taken)}, {26, std::uint32_t(n)}, {27, block},
                   {30, std::uint32_t(n) * player_row_size}, {31, std::uint32_t(std::int32_t(wanted))}});
        };
        if (wanted != -1) {
            const auto record = c.u32(c.toc(awards_people)) + c.u32(from) * award_record_size;
            if ((std::int16_t(player_class(c, record)) & wanted) == 0) continue;
        }
        hold_loop();
        c.link(0x1045a288);
        if (player_value(c, stats, from, statistic) == zero) continue;
        const auto to = block + std::uint32_t(taken) * player_row_size;
        for (const auto& field : player_fields) copy_field(c, to, from, field);
        ++taken;
    }
    c.put32(count_at, std::uint32_t(taken));
    return block;
}

std::uint32_t player_class(Cpu& c, std::uint32_t record) {
    const auto at = [&](u32 offset) { return c.u8(record + offset); };
    const auto signed_at = [&](u32 offset) { return std::int32_t(std::int8_t(c.u8(record + offset))); };
    constexpr std::uint8_t full = 20;
    if (at(0x0f) == full) return 1;
    if (at(0x10) == full || at(0x11) == full || at(0x16) == full) {
        const bool any = at(0x13) == full || at(0x12) == full || at(0x14) == full;
        if (!any) return 4;
        // 1.5 times the +0x11 byte against the three bytes' sum (the sum is added as +0x13 + (+0x12 + +0x14)).
        const auto sum = signed_at(0x13) + (signed_at(0x12) + signed_at(0x14));
        if (one_and_a_half * double(signed_at(0x11)) > double(sum)) return 4;
    }
    if (at(0x13) == full || at(0x12) == full || at(0x14) == full) {
        if (signed_at(0x15) < 20) return 0x10;
        const auto last = signed_at(0x19);
        if (last < signed_at(0x18) || last < signed_at(0x17)) return 0x10;
    }
    return 0x40;
}

std::uint32_t club_bytes_through_chain(Cpu& c, std::uint32_t stats, std::uint32_t club, std::uint32_t first_at,
                                       std::uint32_t second_at, std::uint32_t third_at) {
    Frame frame(c, 0x10462870, 0x60, {.first_gpr = 23});
    // r23 the index, r24 four times it, r25 the competition asked, r26 the pool, r27 the object, r28 the club, r29-r31 the outputs.
    auto index = std::int32_t(std::int8_t(c.u32(c.u32(stats + stats::competition) + competition_record::chain_index)));
    auto scaled = std::uint32_t(index) << 2;
    const auto hold_index = [&] { c.set({{23, std::uint32_t(index)}, {24, scaled}}); };
    hold_index();
    c.set({{26, pool(c)}, {27, stats}, {28, club}, {29, first_at}, {30, second_at}, {31, third_at}});
    for (; std::int8_t(index) >= -1; --index, scaled -= 4, hold_index()) {
        const auto asked = index == -1 ? c.u32(stats + stats::competition)
                                       : c.u32(c.u32(c.u32(stats + stats::competition) + competition_record::chain_table) + scaled);
        c.set(25, asked);
        // The competition's virtual that tells whether the club belongs to it (the glue saves the TOC at sp+0x14).
        const auto ask = [&](u32 slot, u32 back) {
            c.set({{3, asked}, {4, club}, {12, c.u32(c.u32(asked) + slot)}});
            c.call(virtual_call, back);
            c.set(2, c.u32(frame.at(0x14)));
            return std::int8_t(c.r(3)) != 0;
        };
        if (!ask(virtual_applies, 0x104628e4)) continue;
        // A row for the club of its own, asked what the virtual says about it.
        c.set(3, fixed_row_size);
        c.call(operator_new, 0x104628f8);
        const auto row = c.r(3);
        c.set(23, row);
        if (row != 0)
            for (const u32 date : {0x20u, 0x28u, 0x34u, 0x3cu, 0x48u, 0x50u, 0x5cu, 0x64u}) put_default_date(c, row + date);
        c.put32(stats + stats::fixed_club_row, row);
        if (c.u32(stats + stats::fixed_club_row) == 0) {
            c.set({{3, pool(c) + 0x2604}, {4, pool(c) + 0x22}, {5, 0x1d01}});
            c.call(failed_assertion, 0x10462960);
        }
        const auto fills = ask(virtual_fills, 0x10462974);
        const auto fixed = c.u32(stats + stats::fixed_club_row);
        if (fills) {
            c.put8(first_at, c.u8(fixed + club_row::first_out));
            c.put8(second_at, c.u8(c.u32(stats + stats::fixed_club_row) + club_row::second_out));
            c.put8(third_at, c.u8(c.u32(stats + stats::fixed_club_row) + club_row::third_out));
            c.set(3, c.u32(stats + stats::fixed_club_row));
            c.call(operator_delete, 0x104629ac);
            c.put32(stats + stats::fixed_club_row, 0);
            return 1;
        }
        c.set(3, fixed);
        c.call(operator_delete, 0x104629c4);
        c.put32(stats + stats::fixed_club_row, 0);
        break;
    }
    c.link(0x104629f0);
    if (const auto row = find_club_row(c, stats, club)) {
        c.put8(first_at, c.u8(row + club_row::first_out));
        c.put8(second_at, c.u8(row + club_row::second_out));
        c.put8(third_at, c.u8(row + club_row::third_out));
    }
    return 0;
}
}

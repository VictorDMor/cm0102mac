// COMP_STATS.CPP block 3a: the statistics object's lifecycle (tools/comp_stats_audit.py): its construction, its reset
// at a season's end, its destruction, and the routines they run: the 22 copies of a record kind, the cleared record block,
// the history table of the club rows and the comparator of its entries. Native-first like blocks 1 and 2a
// (comp_stats_queries.cpp, comp_stats_update.cpp): a frame is built only where something needs the original's, which is
// every routine that calls guest code (the allocator, the store, the sorts: their callees must find the original frame
// chain and the registers the original holds there) and every assertion report; the bare copies and the cleared block
// build none. Nothing here reaches a captured stack reader (tools/stack_contract.py module COMP_STATS.CPP names none of
// these routines; no capture reaches the constructor, the destructor or the reset).
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "qsort4x.hpp"
#include <cassert>
#include <iterator>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

constexpr std::uint32_t operator_new = 0x10773520, operator_delete = 0x107735a0;        // the object's storage
constexpr std::uint32_t heap_allocate = 0x10775130, heap_free = 0x10775170, memory_set = 0x10778300;
constexpr std::uint32_t exit_program = 0x1076f7d0;
constexpr std::uint32_t store_name = 0x10746280, store_construct = 0x10748bb0;          // the store of the kept records
constexpr std::uint32_t store_destroy = 0x10748c80, store_put = 0x10748ce0;
constexpr std::uint32_t store_entry_size = 0x2c0;  // the season (a halfword) and a record block's 22 records, at +4

// A date as DATE.CPP's 0x10715880 sets it (a leaf routine: a halfword 40, a halfword 1972, a byte 1): the default.
void put_default_date(Cpu& c, std::uint32_t at) {
    c.put16(at, 0x28);
    c.put16(at + 2, 0x7b4);
    c.put8(at + 4, 1);
}
// The 25 dates of a record block (offsets in it), which the constructor sets in both blocks.
constexpr std::uint16_t date_offsets[] = {0x3c,  0x64,  0x94,  0xb8,  0xe0,  0xe8,  0xf8,  0x100, 0x110,
                                          0x118, 0x128, 0x130, 0x150, 0x174, 0x17c, 0x1b4, 0x1d8, 0x200,
                                          0x224, 0x234, 0x24c, 0x254, 0x278, 0x290, 0x298};

// A single copied through a double (lfs, stfs): the bits, except that a signaling NaN gets its quiet bit.
std::uint32_t single_bits(std::uint32_t bits) {
    const bool nan = (bits & 0x7f800000) == 0x7f800000 && (bits & 0x007fffff) != 0;
    return nan ? bits | 0x00400000 : bits;
}
// A row array in the object, emptied: no rows, no capacity, no count, and the "not sorted" mark.
void empty_rows(Cpu& c, std::uint32_t stats, std::uint32_t rows) {
    c.put32(stats + rows, 0);
    c.put32(stats + rows + 4, 0);
    c.put32(stats + rows + 8, 0);
    c.put8(stats + rows + 0xc, 0xfe);
}
// The club rows (+0xc) or the player rows (+0x1c) freed, as the destructor and the reset do it; `back` is the return
// address of the original's call of the allocator's free.
void release_rows(Cpu& c, std::uint32_t stats, std::uint32_t rows, std::uint32_t back) {
    const auto at = c.u32(stats + rows);
    if (at == 0) return;
    c.set(3, at);
    c.call(heap_free, back);
    empty_rows(c, stats, rows);
}

// One record kind of a record block: its offset in the block and its fields in the order the original copies them (the
// field's offset in the record, its width in bytes; 5: a single, which the original loads and stores as one (lfs/stfs),
// so that a signaling NaN comes out quiet).
struct Field {
    std::uint8_t offset, width;
};
struct Kind {
    std::uint16_t offset;
    std::uint16_t first, count;  // in copied_fields
};
constexpr Field copied_fields[] = {
    {0x0, 1}, {0x4, 4}, {0x0, 2}, {0x4, 4}, {0x8, 2}, {0x0, 2}, {0x4, 4}, {0x8, 2}, {0x0, 2}, {0x4, 4}, {0x8, 2},
    {0x0, 1}, {0x1, 1}, {0x4, 4}, {0x8, 2}, {0x0, 4}, {0x6, 2}, {0x4, 2}, {0x8, 1}, {0xc, 4}, {0x10, 2}, {0x12, 2},
    {0x14, 1}, {0x18, 4}, {0x1c, 4}, {0x20, 1}, {0x21, 1}, {0x24, 4}, {0x0, 4}, {0x6, 2}, {0x4, 2}, {0x8, 1},
    {0xc, 4}, {0x10, 2}, {0x12, 2}, {0x14, 1}, {0x18, 4}, {0x1c, 4}, {0x20, 1}, {0x21, 1}, {0x24, 4}, {0x0, 4},
    {0x4, 4}, {0x8, 2}, {0x2, 2}, {0x0, 2}, {0x4, 1}, {0x8, 4}, {0xc, 2}, {0xe, 2}, {0x10, 1}, {0x14, 4}, {0x18, 4},
    {0x1c, 1}, {0x1d, 1}, {0x20, 4}, {0x2, 2}, {0x0, 2}, {0x4, 1}, {0x8, 4}, {0xc, 2}, {0xe, 2}, {0x10, 1}, {0x14, 4},
    {0x18, 4}, {0x1c, 1}, {0x1d, 1}, {0x20, 4}, {0x0, 4}, {0x6, 2}, {0x4, 2}, {0x8, 1}, {0xe, 2}, {0xc, 2}, {0x10, 1},
    {0x14, 4}, {0x0, 4}, {0x6, 2}, {0x4, 2}, {0x8, 1}, {0xe, 2}, {0xc, 2}, {0x10, 1}, {0x14, 4}, {0x0, 4}, {0x6, 2},
    {0x4, 2}, {0x8, 1}, {0xe, 2}, {0xc, 2}, {0x10, 1}, {0x14, 4}, {0x0, 4}, {0x6, 2}, {0x4, 2}, {0x8, 1}, {0xe, 2},
    {0xc, 2}, {0x10, 1}, {0x14, 4}, {0x0, 1}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x16, 2}, {0x14, 2},
    {0x18, 1}, {0x1c, 4}, {0x20, 2}, {0x0, 1}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x16, 2}, {0x14, 2},
    {0x18, 1}, {0x1e, 2}, {0x1c, 2}, {0x20, 1}, {0x24, 4}, {0x28, 2}, {0x2a, 2}, {0x2c, 1}, {0x30, 4}, {0x34, 4},
    {0x38, 1}, {0x39, 1}, {0x3c, 4}, {0x0, 1}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x16, 2}, {0x14, 2},
    {0x18, 1}, {0x1c, 4}, {0x20, 2}, {0x0, 5}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x16, 2}, {0x14, 2},
    {0x18, 1}, {0x1c, 1}, {0x20, 4}, {0x24, 2}, {0x0, 1}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x16, 2},
    {0x14, 2}, {0x18, 1}, {0x1c, 4}, {0x20, 2}, {0x0, 1}, {0x1, 1}, {0x4, 4}, {0x8, 4}, {0xc, 4}, {0x10, 4},
    {0x16, 2}, {0x14, 2}, {0x18, 1}, {0x1c, 4}, {0x20, 2}, {0x2, 2}, {0x0, 2}, {0x4, 1}, {0x8, 4}, {0xc, 4},
    {0x10, 4}, {0x14, 4}, {0x1a, 2}, {0x18, 2}, {0x1c, 1}, {0x22, 2}, {0x20, 2}, {0x24, 1}, {0x28, 4}, {0x2c, 2},
    {0x2e, 2}, {0x30, 1}, {0x34, 4}, {0x38, 4}, {0x3c, 1}, {0x3d, 1}, {0x40, 4}, {0x2, 2}, {0x0, 2}, {0x4, 1},
    {0x8, 4}, {0xc, 4}, {0x10, 4}, {0x14, 4}, {0x1a, 2}, {0x18, 2}, {0x1c, 1}, {0x22, 2}, {0x20, 2}, {0x24, 1},
    {0x28, 4}, {0x2c, 2}, {0x2e, 2}, {0x30, 1}, {0x34, 4}, {0x38, 4}, {0x3c, 1}, {0x3d, 1}, {0x40, 4},
};
constexpr Kind kinds[] = {
    {0x0, 0, 2},  // 1: 0x10456f10
    {0x8, 2, 3},  // 2: 0x10456ef0
    {0x14, 5, 3},  // 3: 0x10456ed0
    {0x20, 8, 3},  // 4: 0x10456eb0
    {0x2c, 11, 4},  // 5: 0x10456e80
    {0x38, 15, 13},  // 6: 0x10456e10
    {0x60, 28, 13},  // 7: 0x10456da0
    {0x88, 41, 3},  // 8: 0x10456d80
    {0x94, 44, 12},  // 9: 0x10456d10
    {0xb8, 56, 12},  // 10: 0x10456ca0
    {0xdc, 68, 8},  // 11: 0x10456c50
    {0xf4, 76, 8},  // 12: 0x10456c00
    {0x10c, 84, 8},  // 13: 0x10456bb0
    {0x124, 92, 8},  // 14: 0x10456b60
    {0x13c, 100, 10},  // 15: 0x10456b00
    {0x160, 110, 20},  // 16: 0x10456a50
    {0x1a0, 130, 10},  // 17: 0x104569f0
    {0x1c4, 140, 11},  // 18: 0x10456990
    {0x1ec, 151, 10},  // 19: 0x10456930
    {0x210, 161, 11},  // 20: 0x104568d0
    {0x234, 172, 22},  // 21: 0x10456810
    {0x278, 194, 22},  // 22: 0x10456750
};

constexpr std::uint32_t kind_count = std::size(kinds);
}

void copy_record(Cpu& c, std::uint32_t kind, std::uint32_t dest, std::uint32_t source) {
    assert(kind >= 1 && kind <= kind_count);
    const auto& record = kinds[kind - 1];
    for (std::uint32_t n = 0; n < record.count; ++n) {
        const auto field = copied_fields[record.first + n];
        switch (field.width) {
        case 1: c.put8(dest + field.offset, c.u8(source + field.offset)); break;
        case 2: c.put16(dest + field.offset, c.u16(source + field.offset)); break;
        case 5: c.put32(dest + field.offset, single_bits(c.u32(source + field.offset))); break;
        default: c.put32(dest + field.offset, c.u32(source + field.offset)); break;
        }
    }
}

// 0x1045efd0: the 22 records of a block, kind 1 to 22, each at its offset in both (the original copies them inline).
void copy_record_block(Cpu& c, std::uint32_t dest, std::uint32_t source) {
    for (std::uint32_t kind = 1; kind <= kind_count; ++kind) {
        const auto offset = kinds[kind - 1].offset;
        copy_record(c, kind, dest + offset, source + offset);
    }
}

std::uint32_t clear_record_block(Cpu& c, std::uint32_t block) {
    if (block == 0) [[unlikely]] {
        Frame frame(c, 0x104616f0, 0x70, {.first_gpr = 30});
        assertion(c, frame, 0x10461728, 0x40, 0x38, 0x1a84, {{30, buffer(c)}, {31, pool(c)}});
        return 0;
    }
    constexpr std::uint32_t unset = 0xffffffff;
    // The ids and counts are -1 in whatever width they have; the leader's value of kind 18 is the single -1.0.
    for (const std::uint32_t at : {0x04u, 0x38u, 0x60u, 0x88u, 0x9cu, 0xc0u, 0xdcu, 0xf4u, 0x10cu, 0x124u, 0x25cu, 0x2a0u})
        c.put32(block + at, unset);
    for (const std::uint32_t at : {0x00u, 0x2cu, 0x13cu, 0x160u, 0x1a0u, 0x1ecu, 0x210u}) c.put8(block + at, 0xff);
    for (const std::uint32_t at : {0x08u, 0x14u, 0x20u}) c.put16(block + at, 0xffff);
    c.put32(block + 0x1c4, single_bits(c.u32(singles(c))));
    return 1;
}

void rebuild_history(Cpu& c, std::uint32_t stats) {
    Frame frame(c, 0x10456f30, 0x80, {.first_gpr = 26});
    c.set({{26, pool(c)}, {27, buffer(c)}, {31, stats}});
    if (const auto table = c.u32(stats + stats::history_table)) {
        c.set(3, table);
        c.call(heap_free, 0x10456f5c);
        c.put32(stats + stats::history_table, 0);
        c.put32(stats + stats::history_capacity, 0);
        c.put32(stats + stats::history_used, 0);
    }
    const auto count = c.u32(stats + stats::club_count);
    if (count == 0) return;
    c.put32(stats + stats::history_capacity, count);
    c.put32(stats + stats::history_used, 0);
    c.set(3, count * 0x1c);
    c.call(heap_allocate, 0x10456f90);
    const auto table = c.r(3);
    c.put32(stats + stats::history_table, table);
    if (table == 0) {
        assertion(c, frame, 0x10456fb4, 0x40, 0x38, 0x5f7, {});
        c.put32(stats + stats::history_capacity, 0);
        return;
    }
    // One entry per club row: the club's id, then four groups of (count, day, year) from the row's four groups of
    // five words (+0x1c, +0x30, +0x44, +0x58; the count is the low half of the first word).
    const auto rows = c.u32(stats + stats::club_rows);
    std::uint32_t used = 0;
    for (std::int32_t n = 0; n < std::int32_t(count); ++n, ++used) {
        const auto row = rows + std::uint32_t(n) * club_row_size, entry = table + used * 0x1c;
        c.put32(entry, c.u32(row));
        for (std::uint32_t group = 0; group < 4; ++group) {
            const auto from = row + 0x1c + 0x14 * group, to = entry + 4 + 6 * group;
            c.put16(to, c.u16(from + 2));
            c.put16(to + 2, c.u16(from + 4));
            c.put16(to + 4, c.u16(from + 6));
        }
    }
    c.put32(stats + stats::history_used, used);
    c.put32(stats + stats::history_capacity, used);
    // The registers the loop leaves, when it runs: the rows' address in r26-r30.
    if (std::int32_t(count) > 0) c.set({{26, rows}, {27, rows}, {28, rows}, {29, rows}, {30, rows}});
    const auto order = c.toc(toc_cell::history_order);
    c.set({{3, table}, {4, used}, {5, 0x1c}, {6, order}});
    c.link(0x104571dc);
    qsort4x::sort(c, table, used, 0x1c, order);
}

std::int32_t compare_first_words(Cpu& c, std::uint32_t first, std::uint32_t second) {
    return std::int32_t(c.u32(first) - c.u32(second));
}

std::uint32_t construct(Cpu& c, std::uint32_t stats, std::uint32_t competition) {
    Frame frame(c, 0x104533a0, 0x80, {.first_gpr = 27});
    c.set({{27, competition}, {29, buffer(c)}, {30, pool(c)}, {31, stats}});
    for (const auto block : {stats::record_block, stats::best_block})
        for (const auto offset : date_offsets) put_default_date(c, stats + block + offset);
    c.set(28, stats + 0x560);  // the last of the base registers the dates went through
    c.put32(stats + stats::fixed_club_row, 0);
    // The store of the kept records is made by the first object alive and kept until the last one is destroyed.
    const auto objects = std::int32_t(c.toc(toc_cell::objects)) + 1;
    c.put32(c.r(2) + std::uint32_t(toc_cell::objects), std::uint32_t(objects));
    if (objects == 1) {
        c.set(3, 8);
        c.call(operator_new, 0x10453584);
        const auto store = c.r(3);
        c.set(28, store);
        if (store != 0) {
            c.set({{3, pool(c)}, {4, pool(c) + 9}});
            c.call(store_name, 0x10453598);
            c.set({{4, c.r(3)}, {3, store}, {5, store_entry_size}});
            c.call(store_construct, 0x104535a8);
        }
        c.put32(c.r(2) + std::uint32_t(toc_cell::store), store);
        if (store == 0) {
            assertion(c, frame, 0x104535c8, 0x40, 0x38, 0x59, {});
            c.set(3, 0xffffffffu);
            c.call(exit_program, 0x10453610);
            return stats;
        }
    }
    empty_rows(c, stats, stats::club_rows);
    empty_rows(c, stats, stats::player_rows);
    c.put32(stats + stats::history_table, 0);
    c.put32(stats + stats::history_capacity, 0);
    c.put32(stats + stats::history_used, 0);
    c.set({{3, stats + stats::match_totals}, {4, 0}, {5, stats::match_totals_size}});
    c.call(memory_set, 0x1045365c);
    c.link(0x10453664);
    clear_record_block(c, stats + stats::record_block);
    c.link(0x1045366c);
    clear_record_block(c, stats + stats::best_block);
    c.put32(stats + stats::store_key_first, 0xffffffff);
    c.put32(stats + stats::store_key_second, 0xffffffff);
    c.put16(stats + stats::results_counter, 0);
    c.put32(stats + stats::competition, competition);
    c.set({{3, stats + stats::record_flags}, {4, 0}, {5, stats::record_flags_size}});
    c.call(memory_set, 0x10453694);
    c.put8(stats + stats::pending_news, 0);
    c.set(3, stats);
    c.link(0x104536a4);
    tally_leading_entry(c, stats);
    return stats;
}

std::uint32_t destroy(Cpu& c, std::uint32_t stats, std::uint32_t release) {
    Frame frame(c, 0x104536c0, 0x40, {.first_gpr = 30});
    c.set({{30, stats}, {31, release}});
    if (stats == 0) return 0;
    release_rows(c, stats, stats::club_rows, 0x104536f0);
    release_rows(c, stats, stats::player_rows, 0x10453718);
    const auto store = c.toc(toc_cell::store);
    if (std::int32_t(c.toc(toc_cell::objects)) == 1 && store != 0) {
        c.set({{3, store}, {4, 1}});
        c.call(store_destroy, 0x10453750);
        c.put32(c.r(2) + std::uint32_t(toc_cell::store), 0);
    }
    if (const auto table = c.u32(stats + stats::history_table)) {
        c.set(3, table);
        c.call(heap_free, 0x10453768);
        c.put32(stats + stats::history_table, 0);
    }
    c.put32(c.r(2) + std::uint32_t(toc_cell::objects), c.toc(toc_cell::objects) - 1);
    if (std::int16_t(release) > 0) {
        c.set(3, stats);
        c.call(operator_delete, 0x1045378c);
    }
    return stats;
}

std::uint32_t reset(Cpu& c, std::uint32_t stats, std::uint32_t keep) {
    Frame frame(c, 0x104564a0, 0x310, {.first_gpr = 28});
    // The kept records are copied to a stack entry (the season at +0x38, the 22 records from +0x3c in the block's
    // layout) for the store. The original first sets the entry's 25 dates to the default, whether it keeps or not:
    // the frame's bytes stay as its (its padding is whatever earlier code left, in both).
    const auto season = frame.at(0x38), entry = frame.at(0x3c);
    for (const auto offset : date_offsets) put_default_date(c, entry + offset);
    c.set({{28, stats}, {29, keep}, {30, entry + 0x278}, {31, entry}});
    if (std::int8_t(keep) != 0) {
        c.put16(season, c.u16(c.u32(stats + stats::competition) + competition_record::season));
        for (std::uint32_t kind = 1; kind <= kind_count; ++kind)
            copy_record(c, kind, entry + kinds[kind - 1].offset, stats + stats::best_block + kinds[kind - 1].offset);
        c.set({{3, c.toc(toc_cell::store)}, {4, stats + stats::store_key_first}, {5, stats + stats::store_key_second}, {6, season}});
        c.call(store_put, 0x104566c8);
    }
    c.set(3, stats + stats::best_block);
    c.link(0x104566d0);
    clear_record_block(c, stats + stats::best_block);
    c.set(3, stats);
    c.link(0x104566d8);
    rebuild_history(c, stats);
    release_rows(c, stats, stats::club_rows, 0x104566e8);
    release_rows(c, stats, stats::player_rows, 0x10456710);
    return 1;
}
}

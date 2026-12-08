#pragma once
// COMP_STATS.CPP's records and constants (tools/comp_stats_audit.py).
#include "guest_abi.hpp"
#include "qsort4x.hpp"
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace cm::aot::comp_stats {
namespace toc {
constexpr std::int32_t context = -0x3770;       // small data: the statistics object the comparators read
constexpr std::int32_t club_order = -0x6194;    // transition vector of compare_club_rows (0x10460e70)
constexpr std::int32_t player_order = -0x6198;  // transition vector of compare_player_rows (0x10460f50)
constexpr std::int32_t clubs = -0x7be8;         // cell holding the club records' base (0x248 bytes each)
constexpr std::int32_t people = -0x7be0;        // cell holding the person records' base (0x70 bytes each)
constexpr std::int32_t pool = -0x4984;          // the unit's strings ("COMP_STATS.CPP" at +0x22)
}
constexpr std::uint32_t club_record_size = 0x248, person_record_size = 0x70;
// The unit's constants (TOC -0x4988: singles -1, 0, 35, 100; TOC -0x498c: doubles, 0.5 at +0x20), pinned by the audit.
constexpr double zero = 0.0f, minutes_per_game = 35.0f, percent = 100.0f, half = 0.5;

// The statistics object.
namespace stats {
constexpr std::uint32_t club_rows = 0x0c, club_count = 0x14, club_sort = 0x18;          // sort: the kind, -1 by id
constexpr std::uint32_t player_rows = 0x1c, player_count = 0x24, player_sort = 0x28;
constexpr std::uint32_t club_leader_value = 0x370, club_leader_id = 0x374, club_leader_flag = 0x378;
constexpr std::uint32_t player_leader_value = 0x4ac, player_leader_name = 0x4b0, player_leader_games = 0x4c8;
constexpr std::uint32_t player_leader_club = 0x4cc, player_leader_flag = 0x4d0;
constexpr std::uint32_t fixed_club_row = 0x5cc;  // when set, every club lookup answers this row
constexpr std::uint32_t club_capacity = 0x10, player_capacity = 0x20;  // rows allocated; the arrays grow by 2 and 22
// The record behind the object (block 2a): the statistics of one competition and the records its results can break.
constexpr std::uint32_t record_block = 0x2c;                              // the records' fields, read by the news (kinds 1..22)
constexpr std::uint32_t tally_count = 0x2c, tally_entry = 0x30;           // the first: the most frequent entry (record_block +0, +4)
constexpr std::uint32_t best_club = 0xb4;                                 // best club leader: value, id, flag halfword
constexpr std::uint32_t best_player = 0x1f0;                              // best player leader: a copy of the block at +0x4ac
constexpr std::uint32_t results_counter = 0x5ac, competition = 0x5b0;     // results counted (halfword), the competition
constexpr std::uint32_t record_flags = 0x5b4, pending_news = 0x5cb;       // record_flags + kind (1..22), set when it is broken
constexpr std::uint32_t match_totals = 0x5d0, match_count = 0x630;        // the sums of add_match_totals, the matches summed
// The lifecycle (block 3a): the history table built from the club rows at +0 (entries, their number at +4, the ones
// filled at +8), the copy of the record block that keeps the best of each kind, the key words of its store, the objects' size.
constexpr std::uint32_t history_table = 0x00, history_capacity = 0x04, history_used = 0x08;
constexpr std::uint32_t best_block = 0x2e8, record_block_size = 0x2bc;    // record_block's twin: 22 records, the kinds' offsets in each
constexpr std::uint32_t store_key_first = 0x5a4, store_key_second = 0x5a8;  // -1 until a record is stored
constexpr std::uint32_t match_totals_size = 0x64, record_flags_size = 0x17, object_size = 0x634;
constexpr std::uint32_t history_entry_size = 0x1c;  // one history table entry (block 3b: its size in the save file)
}
// The small-data cells of the unit: the number of objects alive (the first constructs the store) and the store of the
// records kept from season to season (entries of 0x2c0 bytes: the season, then a record block's 22 records).
namespace toc_cell {
constexpr std::int32_t objects = -0x3778, store = -0x3774;
constexpr std::int32_t history_order = -0x4990;  // transition vector of compare_first_words (0x10462a30)
}
// The competition record's halfword the leaders' flag words take (+0x40) and its id's cell (+4: a pointer to the id).
namespace competition_record {
constexpr std::uint32_t season = 0x40, id_cell = 0x04;
constexpr std::uint32_t chain_table = 0x0c, chain_index = 0x30;  // block 4a: the competitions above it (an array of pointers), the last one's index
}
// The record kinds (1..22): the record statistics after_result asks the object about, and the news item and flag
// byte (stats::record_flags + kind) of each.
namespace record_kind {
constexpr std::int8_t tally = 1, club_leader = 8, player_leader = 0x12, last = 22;
}
// The 25 dates of a record block (offsets in it), which the constructor sets in both blocks and 0x1045c9e0 in its own copy.
constexpr std::uint16_t record_date_offsets[] = {0x3c,  0x64,  0x94,  0xb8,  0xe0,  0xe8,  0xf8,  0x100, 0x110,
                                                 0x118, 0x128, 0x130, 0x150, 0x174, 0x17c, 0x1b4, 0x1d8, 0x200,
                                                 0x224, 0x234, 0x24c, 0x254, 0x278, 0x290, 0x298};
constexpr std::int8_t by_id = -1;
constexpr std::uint32_t club_row_size = 0x7c, player_row_size = 0x30;
// A club row's three bytes that 0x10462870 hands out (block 4a), in the order of its out parameters.
namespace club_row {
constexpr std::uint32_t first_out = 0x77, second_out = 0x76, third_out = 0x78;
}

// A club row: the record's id at +0; the statistic kinds read the bytes and words club_kind_value lists.
// A player row: the person's id at +0, the person's index at +4, the club's index at +8, appearances at +0x0c,
// minutes at +0x2c; the ratios divide halfwords +0x1a..+0x28.
namespace player_row {
constexpr std::uint32_t id = 0x00, person = 0x04, club = 0x08, appearances = 0x0c, minutes = 0x2c;
}

// A row read in guest memory, or a copy of one (the heapsort's native stretch).
struct GuestRow {
    guest::Cpu& c;
    std::uint32_t at;
    std::uint32_t u8(std::uint32_t o) const { return c.u8(at + o); }
    std::int32_t s8(std::uint32_t o) const { return std::int8_t(c.u8(at + o)); }
    std::int32_t s16(std::uint32_t o) const { return c.i16(at + o); }
    std::int32_t s32(std::uint32_t o) const { return std::int32_t(c.u32(at + o)); }
};
struct CopiedRow {
    const std::uint8_t* at;
    std::uint32_t u8(std::uint32_t o) const { return at[o]; }
    std::int32_t s8(std::uint32_t o) const { return std::int8_t(at[o]); }
    std::int32_t s16(std::uint32_t o) const { return std::int16_t(std::uint16_t(at[o] << 8 | at[o + 1])); }
    std::int32_t s32(std::uint32_t o) const {
        return std::int32_t(std::uint32_t(at[o]) << 24 | std::uint32_t(at[o + 1]) << 16 | std::uint32_t(at[o + 2]) << 8 | at[o + 3]);
    }
};

// The conversions and operations as the originals' instructions round them: an integer through the bias and
// `fsubs` (single), `fdivs` and `fmuls` (single; their operands are single values, so the double result rounds to the
// same single), `fmul` (double).
inline double single(std::int64_t value) { return double(float(double(value))); }
inline double divide_single(double a, double b) { return double(float(a / b)); }
inline double multiply_single(double a, double b) { return double(float(a * b)); }

// Statistic `kind` of a club row; kind is 1..19.
template <class Row>
double club_kind_value(const Row& row, int kind) {
    switch (kind) {
    case 1: return single(row.u8(0x04));
    case 2: {
        const auto games = row.u8(0x05);
        return games == 0 ? zero : divide_single(single(row.s32(0x08)), single(games));
    }
    case 3: return single(row.s8(0x0c) + row.s8(0x0d) + row.s8(0x0e) + row.s8(0x0f) + row.s8(0x10));
    case 4: return single(row.s8(0x11) + row.s8(0x12) + row.s8(0x13) + row.s8(0x14) + row.s8(0x15));
    case 5: return single(row.s8(0x16) + row.s8(0x17) + row.s8(0x18) + row.s8(0x19) + row.s8(0x1a));
    case 6: return single(row.s32(0x1c));
    case 7: return single(row.s32(0x30));
    case 8: return single(row.s32(0x44));
    case 9: return single(row.s32(0x58));
    case 10: return single(row.u8(0x6c));
    case 11: return single(row.u8(0x6d));
    case 12: return single(row.u8(0x6e));
    default: return single(row.u8(0x70 + std::uint32_t(kind - 13)));  // 13..19: bytes 0x70..0x76
    }
}

// Statistic `kind` (1..18) of a player row. `games` gives the player's club's games (club kind 1 of its row, 0.0
// without one) for the ratios, which count only a player with 35 minutes a club game.
template <class Row, class Games>
double player_kind_value(const Row& row, int kind, Games&& games) {
    constexpr std::uint32_t byte_kinds[] = {0x0c, 0x0e, 0x0f, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19};
    if (kind <= 12) return single(row.u8(byte_kinds[kind - 1]));
    const auto appearances = row.u8(player_row::appearances);
    // The minutes against 35 a club game, both single (`bge`: only "less" fails).
    const auto played_enough = [&](double club_games) {
        return !(single(row.s32(player_row::minutes)) < multiply_single(minutes_per_game, club_games));
    };
    switch (kind) {
    case 13: {  // percentage of +0x20 in +0x1e, past 20 and past 500 or a quarter of the minutes
        if (!played_enough(games())) return zero;
        const auto attempts = row.s16(0x1e), minutes = row.s32(player_row::minutes);
        if (attempts <= 20 || (attempts <= 500 && attempts <= minutes / 4)) return zero;
        return multiply_single(percent, divide_single(single(row.s16(0x20)), single(attempts)));
    }
    case 14:
    case 15: {  // +0x22 (+0x24) an appearance, from 150 minutes
        if (!played_enough(games()) || row.s32(player_row::minutes) < 150) return zero;
        return divide_single(single(row.s16(kind == 14 ? 0x22 : 0x24)), single(appearances));
    }
    case 16: {  // percentage of +0x28 in +0x26
        if (!played_enough(games())) return zero;
        const auto attempts = row.s16(0x26), minutes = row.s32(player_row::minutes);
        const bool counted = attempts > 24 || (attempts > 4 && minutes / attempts <= 45) ||
                             (row.s32(player_row::minutes) > 540 && attempts > 10);
        if (!counted) return zero;
        return multiply_single(percent, divide_single(single(row.s16(0x28)), single(attempts)));
    }
    case 17: {  // +0x1a an appearance, for half the club's games
        const auto club_games = games();
        if (!(single(appearances) >= club_games * half) || appearances == 0) return zero;
        return divide_single(single(row.s16(0x1a)), single(appearances));
    }
    default:  // 18: +0x0f an appearance
        return appearances == 0 ? zero : divide_single(single(row.u8(0x0f)), single(appearances));
    }
}

// The comparators' order of two values: descending, or ascending (club kind 11, player kind 18); 0 for equal or
// unordered values, which then go by id.
inline std::int32_t value_order(double first, double second, bool ascending) {
    if (first < second) return ascending ? -1 : 1;
    if (first > second) return ascending ? 1 : -1;
    return 0;
}
inline std::int32_t id_order(std::int32_t first, std::int32_t second) { return first > second ? 1 : first < second ? -1 : 0; }

// What every translation unit of the module shares: the assertion report, the unit's cells and its date helpers.
namespace detail {
using Registers = std::initializer_list<std::pair<unsigned, std::uint32_t>>;
// The object the comparators read (TOC -0x3770), and the original's sort call (0x10768300 through its C++ owner), which reads
// its arguments from r3-r6; `back` is the return address of the original's call.
inline void set_context(guest::Cpu& c, std::uint32_t stats) { c.put32(c.r(2) + std::uint32_t(toc::context), stats); }
inline void sort_rows(guest::Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width, std::uint32_t order,
                      std::uint32_t back) {
    c.set({{3, rows}, {4, count}, {5, width}, {6, order}});
    c.link(back);
    qsort4x::sort(c, rows, count, width, order);
}
inline std::uint32_t competition_id(guest::Cpu& c, std::uint32_t competition) {
    return c.u32(c.u32(competition + competition_record::id_cell));
}
// A date as DATE.CPP's 0x10715880 sets it (a leaf routine: a halfword 40, a halfword 1972, a byte 1): the default.
inline void put_default_date(guest::Cpu& c, std::uint32_t at) {
    c.put16(at, 0x28);
    c.put16(at + 2, 0x7b4);
    c.put8(at + 4, 1);
}
// A date (a halfword, a halfword and a byte) copied.
inline void copy_date(guest::Cpu& c, std::uint32_t from, std::uint32_t to) {
    c.put16(to, c.u16(from));
    c.put16(to + 2, c.u16(from + 2));
    c.put8(to + 4, c.u8(from + 4));
}
inline std::uint32_t flag(guest::Cpu& c) { return c.toc(-0x7bac); }
inline std::uint32_t buffer(guest::Cpu& c) { return c.toc(-0x7ba8); }
inline std::uint32_t pool(guest::Cpu& c) { return c.toc(toc::pool); }
inline std::uint32_t singles(guest::Cpu& c) { return c.toc(-0x4988); }
// The unit's assertion report (line `line` of COMP_STATS.CPP), from the original frame's buffers (`name`, `extension`:
// their offsets there), with the non-volatile registers the original holds there (the report's callees save them:
// stack bytes of the report while it runs). `at` is the address of the original's first call of the report.
inline void assertion(guest::Cpu& c, const guest::Frame& frame, std::uint32_t at, std::uint32_t name, std::uint32_t extension,
                      std::uint32_t line, Registers registers) {
    c.set(registers);
    const auto strings = pool(c);
    guest::report_assertion(c, {at, strings + 0x22, strings + 0x31, strings + 0x3e, frame.at(std::int32_t(name)),
                                frame.at(std::int32_t(extension)), line});
}
}
}

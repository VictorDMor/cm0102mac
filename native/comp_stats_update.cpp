// COMP_STATS.CPP block 2a, the update side: the rows of a new club or player, the lineup totals of a match, the
// tally of the competition's most frequent entry and what a result changes in the leaders and records
// (tools/comp_stats_audit.py). Native-first like block 1 (comp_stats_queries.cpp); the news items of the records are
// comp_stats_records.cpp. A frame is built only where something needs the original's: a call into guest code, an
// assertion's buffers, and 0x104573c0's, whose bytes STAFF_CONTRACTS.CPP and CUP.CPP read later
// (tools/stack_contract.py module COMP_STATS.CPP).
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "comp_util.hpp"
#include "qsort4x.hpp"
#include <array>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;

constexpr std::uint32_t friendly_test = 0x10494d20;        // FRIENDLY.CPP, still generated
constexpr std::uint32_t news_start = 0x102bdf90, news_file = 0x102cc9e0;  // NEWS.CPP
constexpr std::uint32_t bsearch = 0x10775600, memory_free = 0x10775170, reallocate = 0x107751b0;
constexpr std::uint32_t memory_allocate = 0x107735f0, memory_release = 0x10773610, memory_set = 0x10778300;
constexpr std::uint32_t date_of_day = 0x107156b0, exit_program = 0x1076f7d0;
constexpr std::uint32_t news_buffer_offset = 0x38;         // 0x104573c0's news buffer, in its frame

using Registers = std::initializer_list<std::pair<unsigned, std::uint32_t>>;
// The unit's assertion report (line `line` of COMP_STATS.CPP), as block 1's.
void assertion(Cpu& c, const Frame& frame, std::uint32_t at, std::uint32_t name, std::uint32_t extension, std::uint32_t line,
               Registers registers) {
    c.set(registers);
    const auto pool = c.toc(toc::pool);
    guest::report_assertion(c, {at, pool + 0x22, pool + 0x31, pool + 0x3e, frame.at(std::int32_t(name)),
                                frame.at(std::int32_t(extension)), line});
}
std::uint32_t flag(Cpu& c) { return c.toc(-0x7bac); }
std::uint32_t buffer(Cpu& c) { return c.toc(-0x7ba8); }
std::uint32_t pool(Cpu& c) { return c.toc(toc::pool); }
std::uint32_t competition_id(Cpu& c, std::uint32_t competition) { return c.u32(c.u32(competition + competition_record::id_cell)); }

// A date (DATE.CPP 0x107156b0) of the day word `day` (a halfword, sign-extended) and `year` (unsigned), written to `at`:
// a halfword, a halfword and a byte.
void date_of(Cpu& c, std::uint32_t at, std::int16_t day, std::uint16_t year, std::uint32_t back) {
    c.set({{3, at}, {4, std::uint32_t(std::int32_t(day))}, {5, year}});
    c.call(date_of_day, back);
}
void copy_date(Cpu& c, std::uint32_t from, std::uint32_t to) {
    c.put16(to, c.u16(from));
    c.put16(to + 2, c.u16(from + 2));
    c.put8(to + 4, c.u8(from + 4));
}

// One array of rows and how it grows: the object's offsets, the row size and the rows added, then the original's
// assertion sites (a null record; no memory for the larger array) and return addresses.
struct Report {
    std::uint32_t at, name, extension, line;
};
struct Rows {
    std::uint32_t rows, capacity, count, size, growth;
    Report null_record, no_memory;
    std::uint32_t after_reallocate, after_exit, after_set;
};
constexpr Rows club_rows = {stats::club_rows, stats::club_capacity, stats::club_count, club_row_size, 2,
                            {0x10460b9c, 0x68, 0x40, 0x18c9}, {0x10460c2c, 0x48, 0x38, 0x18d7}, 0x10460c08, 0x10460c70, 0x10460ca0};
constexpr Rows player_rows = {stats::player_rows, stats::player_capacity, stats::player_count, player_row_size, 22,
                              {0x10460d20, 0x68, 0x40, 0x1902}, {0x10460db0, 0x48, 0x38, 0x1910}, 0x10460d8c, 0x10460df4, 0x10460e24};
// The next free row of the array, zeroed, growing the array first when it is full (realloc through the allocator, the
// game's exit when there is no memory); 0 after an assertion (null record) or the exit. The caller holds the original's
// registers; the row's address goes to r28 as there.
std::uint32_t zeroed_new_row(Cpu& c, const Frame& frame, std::uint32_t stats, const Rows& array, std::uint32_t record) {
    const auto report = [&](const Report& r) { assertion(c, frame, r.at, r.name, r.extension, r.line, {}); };
    if (record == 0) {
        report(array.null_record);
        return 0;
    }
    if (c.i32(stats + array.count) == c.i32(stats + array.capacity)) {
        c.put32(stats + array.capacity, c.u32(stats + array.capacity) + array.growth);
        c.set({{3, c.u32(stats + array.rows)}, {4, c.u32(stats + array.capacity) * array.size}});
        c.call(reallocate, array.after_reallocate);
        c.put32(stats + array.rows, c.r(3));
        if (c.u32(stats + array.rows) == 0) {
            report(array.no_memory);
            c.set(3, 0xffffffffu);
            c.call(exit_program, array.after_exit);
            c.put32(stats + array.capacity, 0);
            return 0;
        }
    }
    const auto row = c.u32(stats + array.rows) + c.u32(stats + array.count) * array.size;
    c.set({{28, row}, {3, row}, {4, 0}, {5, array.size}});
    c.call(memory_set, array.after_set);
    return row;
}

// The sums of a lineup slot's bytes into the object's totals (add_match_totals): the object's offset of each total and
// the slot's offset of the byte it adds.
constexpr std::array<std::uint8_t, 9> shared_bytes = {0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x25, 0x26, 0x21};      // +0x5d0..+0x5f0
constexpr std::array<std::uint8_t, 3> side_bytes = {0x25, 0x26, 0x21};                                          // +0x5f4 (home), +0x600
constexpr std::array<std::uint8_t, 9> other_bytes = {0x27, 0x28, 0x47, 0x2b, 0x29, 0x2a, 0x35, 0x2c, 0x2d};      // +0x60c..+0x62c
constexpr std::uint32_t side_stride = 0x664, slot_stride = 0x4c, first_slot = 0x194, slots = 20, side_totals = 0x5f4;

// Whether the object's competition is one of the current ones (COMP_UTIL 0x104646d0, asked of its id).
bool competition_current(Cpu& c, std::uint32_t stats) {
    return comp_util::competition_is_active(c, std::int32_t(competition_id(c, c.u32(stats + stats::competition))));
}
}

bool records_statistic(Cpu& c, std::uint32_t stats, std::int8_t kind) {
    Frame frame(c, 0x1045a7f0, 0x40, {.first_gpr = 30});
    c.set({{30, stats}, {31, std::uint32_t(std::int32_t(kind))}});
    const auto competition = c.u32(stats + stats::competition);
    c.set({{3, c.u32(c.toc(-0x7b54))}, {4, c.u32(competition + competition_record::id_cell)}});
    c.call(friendly_test, 0x1045a820);
    if (std::int8_t(c.r(3)) != 0) return false;  // a friendly keeps no statistics
    if (kind == 8) return c.u8(c.u32(stats + stats::competition) + 0x42) != 4;
    if (kind == 2) return competition_current(c, stats);
    return true;
}

std::uint32_t set_club_row_byte(Cpu& c, std::uint32_t stats, std::uint32_t club, std::uint32_t value) {
    Frame frame(c, 0x10457490, 0x80, {.first_gpr = 27});
    c.set({{27, stats}, {28, club}, {29, value}, {30, buffer(c)}, {31, pool(c)}});
    if (club == 0) {
        assertion(c, frame, 0x104574cc, 0x40, 0x38, 0x680, {});
        return flag(c);
    }
    c.link(0x10457514);
    auto row = find_club_row(c, stats, club);
    if (row == 0) {
        c.link(0x10457528);
        row = add_club_row(c, stats, club);
    }
    c.put8(row + 0x75, value);
    return row;
}

void fill_club_row(Cpu& c, std::uint32_t history, std::uint32_t row) {
    // `history` is the table at the object's start: entries (0x1c bytes: the club's id, then four counts each with the
    // two words of a date), their number at +8, freed with the last one.
    Frame frame(c, 0x104571f0, 0x90, {.first_gpr = 26});
    const auto table = c.u32(history);
    if (table == 0) return;
    const auto defaults = c.toc(-0x7b80);  // the default date every row's second date of a group takes
    c.set({{26, history}, {27, row}, {30, defaults}});
    c.put32(frame.at(0x58), c.u32(row));
    c.set({{3, frame.at(0x58)}, {4, table}, {5, c.u32(history + 8)}, {6, 0x1c}, {7, c.toc(-0x4990)}});
    c.call(bsearch, 0x10457238);
    const auto entry = c.r(3);
    if (entry == 0) return;
    c.set(31, entry);
    constexpr std::uint32_t after_date[] = {0x1045725c, 0x104572b0, 0x104572fc, 0x10457348};
    constexpr std::uint32_t date_local[] = {0x50, 0x48, 0x40, 0x38};
    for (std::uint32_t group = 0; group < 4; ++group) {
        const auto from = entry + 4 + 6 * group, to = row + 0x1c + 0x14 * group;
        c.put32(to, std::uint32_t(std::int32_t(c.i16(from))));
        date_of(c, frame.at(date_local[group]), c.i16(from + 2), c.u16(from + 4), after_date[group]);
        if (group == 0) c.set({{28, defaults + 4}, {29, defaults + 2}});  // as the original, after its first date
        copy_date(c, frame.at(date_local[group]), to + 4);
        copy_date(c, defaults, to + 0xc);
    }
    c.put32(history + 8, c.u32(history + 8) - 1);
    if (c.i32(history + 8) == 0) {
        c.set(3, c.u32(history));
        c.call(memory_free, 0x10457398);
        c.put32(history, 0);
        c.put32(history + 4, 0);
    }
}

std::uint32_t add_club_row(Cpu& c, std::uint32_t stats, std::uint32_t club) {
    Frame frame(c, 0x10460b60, 0xa0, {.first_gpr = 27});
    c.set({{27, club}, {28, flag(c)}, {29, buffer(c)}, {30, pool(c)}, {31, stats}});
    const auto row = zeroed_new_row(c, frame, stats, club_rows, club);
    if (row == 0) return 0;
    c.put32(row, c.u32(club));
    c.put32(stats + stats::club_count, c.u32(stats + stats::club_count) + 1);
    c.put8(stats + stats::club_sort, 0xfe);  // not sorted by any statistic
    c.link(0x10460cc8);
    fill_club_row(c, stats, row);
    return row;
}

std::uint32_t add_player_row(Cpu& c, std::uint32_t stats, std::uint32_t player, std::uint32_t person) {
    Frame frame(c, 0x10460ce0, 0xa0, {.first_gpr = 26});
    c.set({{26, player}, {27, person}, {28, flag(c)}, {29, buffer(c)}, {30, pool(c)}, {31, stats}});
    const auto row = zeroed_new_row(c, frame, stats, player_rows, player);
    if (row == 0) return 0;
    c.put32(row, c.u32(player));
    c.put32(row + player_row::person, person);
    c.put8(row + 0x1c, 0xff);
    c.put32(stats + stats::player_count, c.u32(stats + stats::player_count) + 1);
    c.put8(stats + stats::player_sort, 0xfe);
    return row;
}

bool add_match_totals(Cpu& c, std::uint32_t stats, std::uint32_t match) {
    if (match == 0) [[unlikely]] {
        Frame frame(c, 0x10457540, 0x70, {.first_gpr = 30});
        c.set({{30, buffer(c)}, {31, pool(c)}});
        assertion(c, frame, 0x10457578, 0x40, 0x38, 0x707, {});
        return false;
    }
    if (std::int8_t(c.u8(match + 0x4c)) != 0) return false;
    c.put32(stats + stats::match_count, c.u32(stats + stats::match_count) + 1);
    const auto add = [&](std::uint32_t total, std::uint32_t slot, std::uint32_t byte) {
        c.put32(stats + total, c.u32(stats + total) + c.u8(slot + byte));
    };
    for (std::uint32_t side = 0; side < 2; ++side) {
        for (std::uint32_t n = 0; n < slots; ++n) {
            const auto slot = match + first_slot + side * side_stride + n * slot_stride;
            // An empty slot (club or player -1) adds nothing; so does a substitute (past the eleventh) who did not play.
            if (c.i32(slot) == -1 || c.i32(slot + 4) == -1) continue;
            if (n > 10 && std::int8_t(c.u8(slot + 0x32)) == -1) continue;
            for (std::uint32_t i = 0; i < shared_bytes.size(); ++i) add(stats::match_totals + 4 * i, slot, shared_bytes[i]);
            for (std::uint32_t i = 0; i < side_bytes.size(); ++i) add(side_totals + 0xc * side + 4 * i, slot, side_bytes[i]);
            for (std::uint32_t i = 0; i < other_bytes.size(); ++i) add(0x60c + 4 * i, slot, other_bytes[i]);
        }
    }
    return true;
}

bool tally_leading_entry(Cpu& c, std::uint32_t stats) {
    Frame frame(c, 0x10461390, 0x90, {.first_gpr = 23});
    const auto values = c.toc(-0x7b50), entry_count = c.toc(-0x7a38), entry_table = c.toc(-0x7a34), order = c.toc(-0x7a3c);
    const auto previous = c.u32(stats + stats::tally_entry);
    c.set({{23, values}, {24, buffer(c)}, {25, pool(c)}, {26, stats}, {27, 0}, {29, previous}, {30, entry_count}, {31, entry_table}});
    // The table's entries (0x1c bytes) sorted so that an entry's equals are adjacent.
    c.set({{3, c.u32(entry_table)}, {4, c.u32(entry_count)}, {5, 0x1c}, {6, order}});
    c.link(0x104613d4);
    qsort4x::sort(c, c.r(3), c.r(4), 0x1c, order);
    const auto bytes = c.u32(values) << 1;  // one halfword per value
    c.set(3, bytes);
    c.call(memory_allocate, 0x104613e0);
    const auto counts = c.r(3);
    c.set(28, counts);
    if (counts == 0) {
        assertion(c, frame, 0x104613fc, 0x40, 0x38, 0x19db, {});
        return false;
    }
    c.set({{3, counts}, {4, 0}, {5, c.u32(values) << 1}});
    c.call(memory_set, 0x10461454);
    bool changed = false, seen = false;
    for (std::int32_t n = 0; n < c.i32(entry_count); ++n) {
        const auto entry = c.u32(entry_table) + 0x1c * std::uint32_t(n);
        if (c.u32(entry + 4) == c.u32(c.u32(stats + stats::competition) + 4)) {
            if (const auto target = c.u32(entry + 8)) {
                const auto at = counts + 2 * c.u32(target);
                const auto count = std::int32_t(c.i16(at)) + 1;
                c.put16(at, std::uint32_t(count));
                const auto best = std::int8_t(c.u8(stats + stats::tally_count));
                if (best == -1 || std::int16_t(count) > best) {
                    c.put8(stats + stats::tally_count, std::uint32_t(count));
                    c.put32(stats + stats::tally_entry, c.u32(target));
                    changed = std::int32_t(previous) != std::int32_t(c.u32(target));
                    c.set(27, changed);
                }
            }
            seen = true;
        } else if (seen) {
            break;
        }
    }
    c.set(3, counts);
    c.call(memory_release, 0x1046150c);
    return changed;
}

std::uint32_t after_result(Cpu& c, std::uint32_t stats) {
    Frame frame(c, 0x10456290, 0x40, {.first_gpr = 30});
    const auto constants = c.toc(-0x498c);  // the unit's doubles: -1.0 at +0x10
    c.set({{30, stats}, {31, constants}});
    const auto flag_byte = [&](std::uint32_t kind) { c.put8(stats + stats::record_flags + kind, 1); c.put8(stats + stats::pending_news, 1); };
    const auto season_of = [&] { return c.u16(c.u32(stats + stats::competition) + competition_record::season); };
    const auto third_result_on = [&] { return c.i16(stats + stats::results_counter) >= 3 && competition_current(c, stats); };

    // The most frequent entry: a fifth appearance is a record.
    c.link(0x104562b4);
    if (records_statistic(c, stats, record_kind::tally)) {
        c.link(0x104562c4);
        if (tally_leading_entry(c, stats) && std::int8_t(c.u8(stats + stats::tally_count)) >= 5) flag_byte(record_kind::tally);
    }

    // The club leader's value (-1 until it is worked out) against the best one yet.
    c.link(0x104562f4);
    if (records_statistic(c, stats, record_kind::club_leader)) {
        if (c.i32(stats + stats::club_leader_value) == -1) {
            c.link(0x10456310);
            record_club_leader(c, stats);
        }
        const auto value = c.i32(stats + stats::club_leader_value), best = c.i32(stats + stats::best_club);
        if (value > -1 && (best == -1 || value > best)) {
            c.put32(stats + stats::best_club, c.u32(stats + stats::club_leader_value));
            c.put32(stats + stats::best_club + 4, c.u32(stats + stats::club_leader_id));
            c.put16(stats + stats::best_club + 8, c.u16(stats + stats::club_leader_flag));
            c.put16(stats + stats::best_club + 8, season_of());
            if (third_result_on()) flag_byte(record_kind::club_leader);
        }
    }

    // The player leader's value (-1.0 until it is worked out) against the best one yet; fewer than a fourth appearance...
    c.link(0x10456390);
    if (records_statistic(c, stats, record_kind::player_leader)) {
        const auto unset = c.f64(constants + 0x10);
        if (unset == double(c.f32(stats + stats::player_leader_value))) {
            c.link(0x104563b0);
            record_player_leader(c, stats);
        }
        const auto value = double(c.f32(stats + stats::player_leader_value)), best = double(c.f32(stats + stats::best_player));
        if (value > unset && (unset == best || value > best)) {
            constexpr std::uint32_t shift = stats::player_leader_value - stats::best_player;  // the block's copy: 0x2bc apart
            c.put_f32(stats + stats::best_player, float(value));
            for (std::uint32_t at : {0x4b0u, 0x4b4u, 0x4b8u, 0x4bcu}) c.put32(stats + at - shift, c.u32(stats + at));
            c.put16(stats + 0x4c2 - shift, c.u16(stats + 0x4c2));
            c.put16(stats + 0x4c0 - shift, c.u16(stats + 0x4c0));
            c.put8(stats + 0x4c4 - shift, c.u8(stats + 0x4c4));
            c.put8(stats + stats::player_leader_games - shift, c.u8(stats + stats::player_leader_games));
            c.put32(stats + stats::player_leader_club - shift, c.u32(stats + stats::player_leader_club));
            c.put16(stats + stats::player_leader_flag - shift, c.u16(stats + stats::player_leader_flag));
            c.put16(stats + stats::player_leader_flag - shift, season_of());
            if (third_result_on() && std::int8_t(c.u8(stats + stats::player_leader_games - shift)) > 3) flag_byte(record_kind::player_leader);
        }
    }
    c.put16(stats + stats::results_counter, std::uint32_t(c.i16(stats + stats::results_counter) + 1));
    return 1;
}

bool flush_record_news(Cpu& c, std::uint32_t stats) {
    // The original's frame and registers are kept at each call: the generated NEWS routines save them below, and
    // STAFF_CONTRACTS.CPP (0x103750e4) and CUP.CPP (0x10482de0) read those bytes later.
    Frame frame(c, 0x104573c0, 0x130, {.first_gpr = 28});
    const auto news_cell = c.toc(-0x7bf0);
    c.set({{28, stats}, {31, news_cell}});
    if (c.u8(stats + stats::pending_news) == 0) return false;
    const auto news = frame.at(std::int32_t(news_buffer_offset));
    for (std::uint32_t kind = 1; kind <= record_kind::last; ++kind) {
        const auto flag_at = stats + stats::record_flags + kind;
        c.set({{28, stats}, {29, kind}, {30, stats::record_flags + kind}, {31, news_cell}});
        if (c.u8(flag_at) == 0) continue;
        c.set({{3, news}, {4, 0x3e9}, {5, 0}});
        c.call(news_start, 0x10457420);
        c.link(0x1045743c);
        fill_record_news(c, competition_id(c, c.u32(stats + stats::competition)), stats + stats::record_block,
                         std::uint32_t(std::int32_t(std::int8_t(kind))), news);
        c.set({{3, c.u32(news_cell)}, {4, news}, {5, c.u32(c.u32(stats + stats::competition) + competition_record::id_cell)}});
        c.call(news_file, 0x10457450);
        c.put8(flag_at, 0);
    }
    c.put8(stats + stats::pending_news, 0);
    return true;
}
}

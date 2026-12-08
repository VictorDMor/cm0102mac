// COMP_STATS.CPP block 1: the statistic values of club and player rows, the lookups, the two comparators and the
// leaders (tools/comp_stats_audit.py). Native-first; frames only where a sort can be reached (comp_stats.hpp).
#include "comp_stats.hpp"
#include "comp_stats_adapter.hpp"
#include "comp_stats_detail.hpp"
#include "native_fp.hpp"
#include "qsort4x.hpp"
#include <optional>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

constexpr std::uint32_t record_name_copy = 0x1030d6e0;  // RECORD_UTILS.CPP, still generated
constexpr std::uint32_t bsearch_entry = 0x10775600;

void set_context(Cpu& c, std::uint32_t stats) { c.put32(c.r(2) + std::uint32_t(toc::context), stats); }
// The original's sort call (0x10768300 through its C++ owner), which reads its arguments from r3-r6.
void sort_rows(Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width, std::uint32_t order, std::uint32_t back) {
    c.set({{3, rows}, {4, count}, {5, width}, {6, order}});
    c.link(back);
    qsort4x::sort(c, rows, count, width, order);
}
std::uint32_t club_address(Cpu& c, std::uint32_t index) { return c.u32(c.toc(toc::clubs)) + index * club_record_size; }

// bsearch (0x10775600) with the comparators' id order (sort kind -1): row 0 first, then halves of [1, count-1].
std::uint32_t search_by_id(Cpu& c, std::int32_t id, std::uint32_t rows, std::uint32_t count, std::uint32_t width) {
    if (count == 0) return 0;
    const auto first = id_order(id, std::int32_t(c.u32(rows)));
    if (first == 0) return rows;
    if (first < 0) return 0;
    std::uint32_t low = 1, high = count - 1;
    while (low <= high) {
        const auto middle = (low + high) >> 1;
        const auto at = rows + width * middle;
        const auto order = id_order(id, std::int32_t(c.u32(at)));
        if (order == 0) return at;
        if (order < 0) high = middle - 1;
        else low = middle + 1;
    }
    return 0;
}
// A club row's lookup when nothing can sort: the fixed row, none, or the search (the rows are by id).
std::uint32_t club_row_sorted(Cpu& c, std::uint32_t stats, std::uint32_t club) {
    if (const auto fixed = c.u32(stats + stats::fixed_club_row)) return fixed;
    const auto rows = c.u32(stats + stats::club_rows);
    if (rows == 0) return 0;
    return search_by_id(c, std::int32_t(c.u32(club)), rows, c.u32(stats + stats::club_count), club_row_size);
}
double club_games_sorted(Cpu& c, std::uint32_t stats, std::uint32_t club) {
    const auto row = club_row_sorted(c, stats, club);
    return row == 0 ? zero : club_kind_value(GuestRow{c, row}, 1);
}

// Where player_value asks for the player's club's games: the assertion site of a null club and the returns of the
// lookup and of the club statistic.
struct GamesSite {
    std::uint32_t assertion_at, name, extension, after_lookup, after_value;
};
// The club's games for a player row, as the original asks for them: an assertion for a null club, the lookup (which
// sorts the club rows by id when they are not), club kind 1 of the row.
template <class SetRegisters>
double club_games(Cpu& c, const Frame& frame, std::uint32_t stats, std::uint32_t row, const GamesSite& site, SetRegisters&& set_registers) {
    const auto club = club_address(c, c.u32(row + player_row::club));
    if (club == 0) {
        set_registers();
        assertion(c, frame, site.assertion_at, site.name, site.extension, 0x8e2, {});
        return zero;
    }
    c.link(site.after_lookup);
    const auto club_row = find_club_row(c, stats, club);
    if (club_row == 0) return zero;
    c.link(site.after_value);
    return club_value(c, stats, club_row, 1);
}
constexpr GamesSite value_sites[] = {
    {0x104586cc, 0xd0, 0x50, 0x10458714, 0x10458728},  // kind 13
    {0x10458808, 0xb0, 0x48, 0x10458850, 0x10458864},  // 14
    {0x10458918, 0x90, 0x40, 0x10458960, 0x10458974},  // 15
    {0x10458a28, 0x70, 0x38, 0x10458a70, 0x10458a84},  // 16
    {0x104585c4, 0xf0, 0x58, 0x1045860c, 0x10458620},  // 17
};

// What compare_player_rows adds to the two values: kind 17 zeroes a player under half his club's games, kinds 13-16
// one under 35 minutes a club game.
template <class Row, class Games>
double comparator_filter(const Row& row, int kind, double value, Games&& games) {
    if (kind == 17) {
        const auto club_games = games();
        return single(row.u8(player_row::appearances)) < club_games * half ? zero : value;
    }
    if ((std::uint8_t(kind - 13) <= 2) || kind == 16) {
        const auto club_games = games();
        return single(row.s32(player_row::minutes)) < multiply_single(minutes_per_game, club_games) ? zero : value;
    }
    return value;
}
}

double club_value(Cpu& c, std::uint32_t stats, std::uint32_t row, std::int8_t kind) {
    (void)stats;
    if (row == 0 || kind < 1 || kind > 19) [[unlikely]] {
        Frame frame(c, 0x10457dc0, 0xb0, {.first_gpr = 28});
        const Registers registers{{28, singles(c)}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}};
        if (row == 0) assertion(c, frame, 0x10457e08, 0x68, 0x40, 0x901, registers);
        else assertion(c, frame, 0x10458214, 0x48, 0x38, 0x9a1, registers);
        return zero;
    }
    return club_kind_value(GuestRow{c, row}, kind);
}

double player_value(Cpu& c, std::uint32_t stats, std::uint32_t row, std::int8_t kind) {
    const bool valid = row != 0 && kind >= 1 && kind <= 18;
    // Kinds 13-17 ask for the club's row, whose lookup can sort: the original's frame from here.
    std::optional<Frame> frame;
    if (!valid || (kind >= 13 && kind <= 17))
        frame.emplace(c, 0x10458340, 0x190, guest::Saves{.first_gpr = 26, .gpr_offset = -0x28, .first_fpr = 31});
    const auto set_registers = [&] {
        c.set({{26, flag(c)}, {27, buffer(c)}, {28, pool(c)}, {29, stats}, {30, singles(c)}, {31, row}});
    };
    if (!valid) [[unlikely]] {
        set_registers();
        if (row == 0) assertion(c, *frame, 0x10458388, 0x130, 0x68, 0x9d2, {});
        else assertion(c, *frame, 0x10458bac, 0x110, 0x60, 0xa7f, {});
        return zero;
    }
    return player_kind_value(GuestRow{c, row}, kind,
                             [&] { return club_games(c, *frame, stats, row, value_sites[kind - 13], set_registers); });
}

double club_stat(Cpu& c, std::uint32_t stats, std::uint32_t club, std::uint32_t kind) {
    Frame frame(c, 0x10457d00, 0x80, {.first_gpr = 27});
    if (club == 0) {
        assertion(c, frame, 0x10457d40, 0x40, 0x38, 0x8e2,
                  {{27, stats}, {28, kind}, {29, singles(c)}, {30, buffer(c)}, {31, pool(c)}});
        return zero;
    }
    c.link(0x10457d8c);
    const auto row = find_club_row(c, stats, club);
    if (row == 0) return zero;
    c.link(0x10457da0);
    return club_value(c, stats, row, std::int8_t(kind));
}

double player_stat(Cpu& c, std::uint32_t stats, std::uint32_t player, std::uint32_t kind) {
    Frame frame(c, 0x10458280, 0x80, {.first_gpr = 27});
    if (player == 0) {
        assertion(c, frame, 0x104582c0, 0x40, 0x38, 0x9b5,
                  {{27, stats}, {28, kind}, {29, singles(c)}, {30, buffer(c)}, {31, pool(c)}});
        return zero;
    }
    c.link(0x1045830c);
    const auto row = find_player_row(c, stats, player);
    if (row == 0) return zero;
    c.link(0x10458320);
    return player_value(c, stats, row, std::int8_t(kind));
}

std::uint32_t find_club_row(Cpu& c, std::uint32_t stats, std::uint32_t club) {
    Frame frame(c, 0x10459b50, 0x100, {.first_gpr = 27});
    // Eight date locals set to the default date (the leaf 0x10715880). One byte of them stays inside a live frame when
    // ref-week ends (0x700fefe4, a byte its owner never writes), so they are left as the original leaves them.
    for (const std::uint32_t local : {0x80u, 0x88u, 0x94u, 0x9cu, 0xa8u, 0xb0u, 0xbcu, 0xc4u}) put_default_date(c, frame.at(local));
    if (const auto fixed = c.u32(stats + stats::fixed_club_row)) return fixed;
    if (club == 0) {
        assertion(c, frame, 0x10459be0, 0x40, 0x38, 0xce1,
                  {{27, stats}, {28, club}, {29, c.toc(toc::club_order)}, {30, buffer(c)}, {31, pool(c)}});
        return 0;
    }
    const auto rows = c.u32(stats + stats::club_rows);
    if (rows == 0) return 0;
    if (std::int8_t(c.u8(stats + stats::club_sort)) != by_id) {
        c.put8(stats + stats::club_sort, std::uint8_t(by_id));
        set_context(c, stats);
        sort_rows(c, rows, c.u32(stats + stats::club_count), club_row_size, c.toc(toc::club_order), 0x10459c6c);
    }
    // bsearch itself, at the original stack pointer: the import bridge 0x10bf7bbc later reads bytes that bsearch and the
    // comparator glue leave below this frame into a file write (ref-week: 417 bytes of 139 writes).
    const auto order = c.toc(toc::club_order);
    c.put32(frame.at(0x60), c.u32(club));  // the key: a row whose id is the club's
    set_context(c, stats);
    c.set({{27, stats}, {28, club}, {29, order}, {30, buffer(c)}, {31, pool(c)}});
    c.set({{3, frame.at(0x60)}, {4, c.u32(stats + stats::club_rows)}, {5, c.u32(stats + stats::club_count)}, {6, club_row_size},
           {7, order}});
    c.call(bsearch_entry, 0x10459c90);
    return c.r(3);
}

std::uint32_t find_player_row(Cpu& c, std::uint32_t stats, std::uint32_t player) {
    Frame frame(c, 0x10459cb0, 0xb0, {.first_gpr = 27});
    if (player == 0) {
        assertion(c, frame, 0x10459cec, 0x40, 0x38, 0xd0e,
                  {{27, stats}, {28, player}, {29, c.toc(toc::player_order)}, {30, buffer(c)}, {31, pool(c)}});
        return 0;
    }
    const auto rows = c.u32(stats + stats::player_rows);
    if (rows == 0) return 0;
    if (std::int8_t(c.u8(stats + stats::player_sort)) != by_id) {
        c.put8(stats + stats::player_sort, std::uint8_t(by_id));
        set_context(c, stats);
        sort_rows(c, rows, c.u32(stats + stats::player_count), player_row_size, c.toc(toc::player_order), 0x10459d78);
    }
    // bsearch itself, at the original stack pointer: the stream-close code (0x10776940/0x10776a40) later reads bytes that
    // the comparator 0x10460f50 leaves below this frame (ref-week's stack audit). The import bridge 0x10bf7bbc reads the key.
    const auto order = c.toc(toc::player_order);
    c.put32(frame.at(0x60), c.u32(player));
    set_context(c, stats);
    c.set({{27, stats}, {28, player}, {29, order}, {30, buffer(c)}, {31, pool(c)}});
    c.set({{3, frame.at(0x60)}, {4, c.u32(stats + stats::player_rows)}, {5, c.u32(stats + stats::player_count)},
           {6, player_row_size}, {7, order}});
    c.call(bsearch_entry, 0x10459d9c);
    return c.r(3);
}

std::int32_t compare_club_rows(Cpu& c, std::uint32_t first, std::uint32_t second) {
    // The frame's saved registers are read later by the import bridge (0x10bf7bbc, ref-week's stack audit).
    Frame frame(c, 0x10460e70, 0x50, guest::Saves{.first_gpr = 30, .gpr_offset = -0x18, .first_fpr = 31});
    auto stats = c.toc(toc::context);
    const auto kind = std::int8_t(c.u8(stats + stats::club_sort));
    if (kind == by_id) return id_order(std::int32_t(c.u32(first)), std::int32_t(c.u32(second)));
    c.link(0x10460eb0);
    const auto a = club_value(c, stats, first, kind);
    stats = c.toc(toc::context);
    c.link(0x10460ec4);
    const auto b = club_value(c, stats, second, std::int8_t(c.u8(stats + stats::club_sort)));
    const bool ascending = c.u8(c.toc(toc::context) + stats::club_sort) == 11;
    if (const auto order = value_order(a, b, ascending)) return order;
    return id_order(std::int32_t(c.u32(first)), std::int32_t(c.u32(second)));
}

std::int32_t compare_player_rows(Cpu& c, std::uint32_t first, std::uint32_t second) {
    // The frame is read later by MAIN.CPP 0x10776940 and 0x10776a40 (ref-week's stack audit).
    Frame frame(c, 0x10460f50, 0x130, guest::Saves{.first_gpr = 23, .gpr_offset = -0x44, .first_fpr = 29});
    auto stats = c.toc(toc::context);
    const auto kind = std::int8_t(c.u8(stats + stats::player_sort));
    if (kind == by_id) return id_order(std::int32_t(c.u32(first)), std::int32_t(c.u32(second)));
    // The registers the original holds across its calls (player_value saves r26-r31 and f31 where an assertion's
    // report finds them).
    c.set({{24, c.toc(-0x498c)}, {25, flag(c)}, {26, c.toc(toc::clubs)}, {27, buffer(c)}, {28, pool(c)}, {29, first},
           {30, singles(c)}, {31, second}});
    c.link(0x10460fac);
    auto a = player_value(c, stats, first, kind);
    c.set_f(31, a);
    stats = c.toc(toc::context);
    c.link(0x10460fc0);
    auto b = player_value(c, stats, second, std::int8_t(c.u8(stats + stats::player_sort)));
    c.set_f(30, b);
    stats = c.toc(toc::context);
    const auto filter_kind = std::int8_t(c.u8(stats + stats::player_sort));
    // The comparator's own sites: the assertion of a null club, the lookup and club statistic, the player's games.
    const auto set_registers = [&] {
        c.set({{23, stats}, {24, c.toc(-0x498c)}, {25, flag(c)}, {26, c.toc(toc::clubs)}, {27, buffer(c)}, {28, pool(c)},
               {29, first}, {30, singles(c)}, {31, second}});
    };
    const auto filtered = [&](std::uint32_t row, double value, const GamesSite& site, std::uint32_t after_games) {
        if (filter_kind == 17) {
            const auto games = club_games(c, frame, stats, row, site, set_registers);
            c.link(after_games);
            const auto appearances = player_value(c, c.toc(toc::context), row, 1);
            return appearances < games * half ? zero : value;
        }
        return comparator_filter(GuestRow{c, row}, filter_kind, value,
                                 [&] { return club_games(c, frame, stats, row, site, set_registers); });
    };
    if (filter_kind == 17) {
        a = filtered(first, a, {0x10461000, 0xb8, 0x50, 0x10461048, 0x1046105c}, 0x1046107c);
        stats = c.toc(toc::context);
        b = filtered(second, b, {0x104610bc, 0x98, 0x48, 0x10461104, 0x10461118}, 0x10461138);
    } else if (std::uint8_t(filter_kind - 13) <= 2 || filter_kind == 16) {
        a = filtered(first, a, {0x10461190, 0x78, 0x40, 0x104611d8, 0x104611ec}, 0);
        stats = c.toc(toc::context);
        b = filtered(second, b, {0x10461258, 0x58, 0x38, 0x104612a0, 0x104612b4}, 0);
    }
    const bool ascending = c.u8(c.toc(toc::context) + stats::player_sort) == 18;
    if (const auto order = value_order(a, b, ascending)) return order;
    return id_order(std::int32_t(c.u32(first)), std::int32_t(c.u32(second)));
}

std::uint32_t record_club_leader(Cpu& c, std::uint32_t stats) {
    Frame frame(c, 0x10461530, 0x50, {.first_gpr = 30});
    const auto rows = c.u32(stats + stats::club_rows);
    if (rows == 0) return 0;
    if (c.u8(stats + stats::club_sort) != 2) {
        c.put8(stats + stats::club_sort, 2);
        set_context(c, stats);
        sort_rows(c, c.u32(stats + stats::club_rows), c.u32(stats + stats::club_count), club_row_size, c.toc(toc::club_order),
                  0x10461588);
    }
    const auto leader = c.u32(stats + stats::club_rows);
    c.link(0x1046159c);
    const auto value = club_value(c, stats, leader, 2);
    native_fp::Arithmetic fp(c);
    c.put32(stats + stats::club_leader_value, std::uint32_t(fp.fctiwz(0, value)));
    c.put32(stats + stats::club_leader_id, c.u32(leader));
    c.put16(stats + stats::club_leader_flag, 0);
    return 1;
}

std::uint32_t record_player_leader(Cpu& c, std::uint32_t stats) {
    Frame frame(c, 0x104615e0, 0x50, {.first_gpr = 30});
    if (c.u32(stats + stats::player_rows) == 0) return 0;
    if (c.u8(stats + stats::player_sort) != 17) {
        if (std::int8_t(c.u8(stats + stats::club_sort)) != by_id) {
            c.put8(stats + stats::club_sort, std::uint8_t(by_id));
            set_context(c, stats);
            sort_rows(c, c.u32(stats + stats::club_rows), c.u32(stats + stats::club_count), club_row_size,
                      c.toc(toc::club_order), 0x10461648);
        }
        c.put8(stats + stats::player_sort, 17);
        set_context(c, stats);
        sort_rows(c, c.u32(stats + stats::player_rows), c.u32(stats + stats::player_count), player_row_size,
                  c.toc(toc::player_order), 0x10461668);
    }
    const auto leader = c.u32(stats + stats::player_rows);
    c.link(0x1046167c);
    c.put_f32(stats + stats::player_leader_value, float(player_value(c, stats, leader, 17)));
    c.link(0x10461690);
    const auto appearances = player_value(c, stats, leader, 1);
    native_fp::Arithmetic fp(c);
    c.put8(stats + stats::player_leader_games, std::uint8_t(fp.fctiwz(0, appearances)));
    const auto person = c.u32(c.toc(toc::people)) + c.u32(leader + player_row::person) * person_record_size;
    c.set({{3, person}, {4, stats + stats::player_leader_name}});
    c.call(record_name_copy, 0x104616bc);
    c.put32(stats + stats::player_leader_club, c.u32(leader + player_row::club));
    c.put16(stats + stats::player_leader_flag, 0);
    return 1;
}

bool club_rows_precede(Cpu& c, const std::uint8_t* first, const std::uint8_t* second) {
    const auto stats = c.toc(toc::context);
    const auto kind = std::int8_t(c.u8(stats + stats::club_sort));
    const CopiedRow a{first}, b{second};
    if (kind != by_id) {
        const auto order = value_order(club_kind_value(a, kind), club_kind_value(b, kind), kind == 11);
        if (order != 0) return order < 0;
    }
    return id_order(a.s32(0), b.s32(0)) < 0;
}

bool player_rows_precede(Cpu& c, const std::uint8_t* first, const std::uint8_t* second) {
    const auto stats = c.toc(toc::context);
    const auto kind = std::int8_t(c.u8(stats + stats::player_sort));
    const CopiedRow a{first}, b{second};
    if (kind != by_id) {
        const auto games_of = [&](const CopiedRow& row) {
            return [&c, stats, row] { return club_games_sorted(c, stats, club_address(c, std::uint32_t(row.s32(player_row::club)))); };
        };
        const auto value_a = comparator_filter(a, kind, player_kind_value(a, kind, games_of(a)), games_of(a));
        const auto value_b = comparator_filter(b, kind, player_kind_value(b, kind, games_of(b)), games_of(b));
        const auto order = value_order(value_a, value_b, kind == 18);
        if (order != 0) return order < 0;
    }
    return id_order(a.s32(0), b.s32(0)) < 0;
}

bool club_order_ready(Cpu& c, std::uint32_t, std::uint32_t, std::uint32_t) {
    if (!comp_stats_owns(0x10460e70) || !comp_stats_owns(0x10457dc0)) return false;
    const auto kind = std::int8_t(c.u8(c.toc(toc::context) + stats::club_sort));
    return kind == by_id || (kind >= 1 && kind <= 19);
}

bool player_order_ready(Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width) {
    if (!comp_stats_owns(0x10460f50) || !comp_stats_owns(0x10458340) || !comp_stats_owns(0x10459b50) ||
        !comp_stats_owns(0x10457dc0))
        return false;
    const auto stats = c.toc(toc::context);
    const auto kind = std::int8_t(c.u8(stats + stats::player_sort));
    if (kind == by_id) return true;
    if (kind < 1 || kind > 18) return false;
    if (kind < 13 || kind > 17) return true;
    // A lookup must neither sort the club rows nor meet a null club (an assertion).
    const bool lookups_read_only = c.u32(stats + stats::fixed_club_row) != 0 || c.u32(stats + stats::club_rows) == 0 ||
                                   std::int8_t(c.u8(stats + stats::club_sort)) == by_id;
    if (!lookups_read_only) return false;
    for (std::uint32_t n = 0; n < count; ++n)
        if (club_address(c, c.u32(rows + n * width + player_row::club)) == 0) return false;
    return true;
}
}

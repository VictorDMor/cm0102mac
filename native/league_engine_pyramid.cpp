// The league engine's season driver (Rules::pyramid, Serie A): the rollover of a country's divisions that the top
// division runs in its new season. link_divisions (+0xb8), the exchange with a level the game does not play, the
// regional regroupings, and the parts of new_season around the driver's own season.
#include "league_engine_detail.hpp"
#include "english_competition_rules.hpp"
#include <algorithm>
#include <vector>
#include <stdexcept>

namespace cm::aot::league_engine {
namespace {
constexpr std::uint32_t club_nation = 0x2c, nation_number = 0x68, record_size = comp::record::size;

const Pyramid& pyramid_of(const Rules& rules) {
    if (!rules.pyramid) throw std::logic_error("league engine: a season driver's role on a league without a pyramid");
    return *rules.pyramid;
}
const PyramidBinding& levels_of(const Profile& p) {
    if (!p.binding.pyramid) throw std::logic_error("league engine: a season driver without its levels' binding");
    return *p.binding.pyramid;
}
// A level's id (its TOC cell's word), its competition object (no bounds test, as the original) and its record.
std::uint32_t level_id(Cpu& c, const Profile& p, std::uint8_t level) { return c.u32(c.toc(levels_of(p).levels[level])); }
std::uint32_t level_object(Cpu& c, const Profile& p, std::uint8_t level) {
    return comp::competition_object(c, level_id(c, p, level));
}
std::uint32_t level_record(Cpu& c, const Profile& p, std::uint8_t level) {
    return c.u32(c.toc(comp::toc::records)) + level_id(c, p, level) * record_size;
}
// The English leagues' exchanges (PyramidExchange::english_conference), below.
void conference_promotion(Cpu&, const Profile&, std::uint32_t object, std::uint32_t mode, const Calls&, std::size_t exchange_site);
void conference_champion(Cpu&, const Profile&, std::uint32_t object);
void feeder_champions(Cpu&, const Profile&, std::uint32_t object);
}

void begin_pyramid_season(Cpu& c, const Profile& p, std::uint32_t object, const Calls& k, std::size_t glue) {
    const auto& py = pyramid_of(season_rules(c, p, object));
    // Virtual +0xb8: this driver's link_divisions.
    k.virtual_call(0xb8, glue, {object, 1});
    if (py.exchange == PyramidExchange::english_conference) {
        // The feeder leagues' champions into the Conference, or the Conference's best club to the Third Division; no regrouping.
        exchange_with_unplayed(c, p, object, level_object(c, p, py.optional_level) != 0);
        return;
    }
    if (level_object(c, p, py.optional_level)) {
        exchange_with_unplayed(c, p, object, true);
        regroup(c, p, object, true);
    } else {
        exchange_with_unplayed(c, p, object, false);
    }
    regroup(c, p, object, false);
}

void end_pyramid_season(Cpu& c, const Profile& p, std::uint32_t object, const Calls& k, std::size_t& glue) {
    const auto& py = pyramid_of(season_rules(c, p, object));
    const auto& limit = py.limit;
    // The limit sites: the optional level's first, then the others'.
    const bool optional = level_object(c, p, py.optional_level) != 0;
    if (!py.level_limits.empty()) {
        // Each level with its own arguments, in listing order; an optional level only when it is in the game.
        std::size_t site = 0;
        for (const auto& each : py.level_limits) {
            const auto level = level_object(c, p, each.level);
            if (each.optional && !level) continue;
            k(callee::limit_club_byte, site++, {level, each.value, each.excluded, each.included, each.minimum});
        }
    } else {
        const auto limited = optional ? py.limited_optional : py.limited;
        std::size_t site = optional ? 0 : py.limited_optional.size();
        for (const auto level : limited)
            k(callee::limit_club_byte, site++,
              {level_object(c, p, level), limit.value, limit.excluded, limit.included, limit.minimum});
    }
    // The lower levels' new seasons (vt +0x10; only the optional level's first division is null-tested).
    for (std::size_t n = 0; n < py.seasons.size(); ++n) {
        // The original's r4 at the first: the competition table it loads the object from.
        if (n < p.binding.season_r4_levels && p.binding.season_r4_table) c.set(4, c.u32(c.toc(comp::toc::competitions)));
        k.virtual_call(0x10, glue++, {level_object(c, p, py.seasons[n])});
    }
    if (!py.seasons_optional.empty() && level_object(c, p, py.seasons_optional[0]))
        for (std::size_t n = 0; n < py.seasons_optional.size(); ++n)
            k.virtual_call(0x10, glue + n, {level_object(c, p, py.seasons_optional[n])});
    glue += py.seasons_optional.size();
}

void link_divisions(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t mode) {
    const auto frame = role_frame(c, p, Role::link_divisions);
    const Calls k{c, p, Role::link_divisions};
    const auto& py = pyramid_of(season_rules(c, p, object));
    std::size_t glue = 0, exchanges = 0;
    const auto run = [&](std::span<const std::uint8_t> prepared, std::span<const Exchange> pairs) {
        for (const auto level : prepared) k.virtual_call(0xac, glue++, {level_object(c, p, level)});
        for (const auto& pair : pairs)
            k(callee::exchange, exchanges++,
              {object, level_object(c, p, pair.upper), level_object(c, p, pair.lower), pair.r6, pair.mode_r7 ? mode : 1, pair.r8,
               pair.r9});
    };
    // The original's r4 and r5 at its first call, where its clone leaves them: a level's id times four and the competition table.
    if (p.binding.link_r4_level >= 0)
        c.set({{4, level_id(c, p, std::uint8_t(p.binding.link_r4_level)) << 2}, {5, c.u32(c.toc(comp::toc::competitions))}});
    run(py.prepared, py.exchanges);
    if (level_object(c, p, py.optional_level)) {
        run(py.prepared_optional, py.exchanges_optional);
        if (py.exchange == PyramidExchange::english_conference) conference_promotion(c, p, object, mode, k, exchanges);
    }
}

void exchange_with_unplayed(Cpu& c, const Profile& p, std::uint32_t object, bool optional) {
    if (pyramid_of(season_rules(c, p, object)).exchange == PyramidExchange::english_conference) {
        if (optional) feeder_champions(c, p, object);
        else conference_champion(c, p, object);
        return;
    }
    const auto role = optional ? Role::rank_pass_2 : Role::rank_pass_1;
    const auto& registers = optional ? levels_of(p).unplayed_optional : levels_of(p).unplayed;
    const guest::Frame frame(c, p.binding.entry(role), registers.frame, {.first_gpr = 19});
    const Calls k{c, p, role};
    const auto& py = pyramid_of(season_rules(c, p, object));
    const auto& ex = optional ? py.unplayed_optional : py.unplayed;
    // The lowest played divisions' objects, read first.
    std::array<std::uint32_t, 3> lowest{};
    for (std::uint8_t n = 0; n < ex.lowest_count; ++n) lowest[n] = level_object(c, p, ex.lowest[n]);
    // The original's r19-r31 at a call of `phase` (0 collect, 1 promote, 2 relegate).
    std::uint32_t list = 0, found = 0, index = 0, row = 0, rows = 0;
    const auto hold = [&](int phase) {
        for (unsigned n = 0; n < 13; ++n) {
            const auto& r = registers.held[n];
            const auto held = phase == 0 ? r.collect : phase == 1 ? r.promote : r.relegate;
            std::uint32_t value = 0;
            switch (held) {
            case Held::caller: continue;
            case Held::object: value = object; break;
            case Held::lowest_0: value = lowest[0]; break;
            case Held::lowest_1: value = lowest[1]; break;
            case Held::lowest_2: value = lowest[2]; break;
            case Held::list: if (!list) continue; value = list; break;
            case Held::found: value = found; break;
            case Held::cursor: value = list + index * 4; break;
            case Held::rows: value = rows; break;
            case Held::index: value = index; break;
            case Held::promoted: value = ex.promoted; break;
            case Held::row: value = row; break;
            case Held::cell: value = c.toc(r.slot); break;
            }
            c.set(19 + n, value);
        }
    };
    const auto club_count = c.toc(toc::club_count);
    hold(0);
    list = k(callee::allocate_block, 0, {c.u32(club_count) << 2});
    if (!list) {
        report(c, p, frame.at(0), role, 0);
        return;
    }
    // The unplayed level's clubs, in the database's order.
    auto club = c.u32(c.toc(toc::clubs));
    for (std::uint32_t at = 0; std::int32_t(at) < c.i32(club_count); ++at, club += club::size) {
        const auto division = c.u32(club + club::division);
        if (!division) continue;
        std::uint32_t nation = 0;
        if (ex.same_nation && !(nation = c.u32(club + club_nation))) continue;
        bool member = false;
        for (std::uint8_t n = 0; n < ex.source_count && !member; ++n) member = c.i32(division) == std::int32_t(level_id(c, p, ex.sources[n]));
        if (!member) continue;
        if (ex.same_nation && c.i32(nation + nation_number) != c.i32(c.toc(levels_of(p).nation))) continue;
        c.put32(list + std::uint32_t(std::int16_t(found)) * 4, club);
        ++found;
    }
    hold(0);
    if (std::int16_t(found) < ex.promoted) {
        k(callee::free_block, 0, {list});
        return;
    }
    // The best of them join the target division; the relegated clubs of the lowest divisions leave for the level.
    k(callee::rank_clubs, 0, {list, found, ex.promoted});
    for (index = 0; index < ex.promoted; ++index) {
        hold(1);
        k(callee::move_in, 0, {object, c.u32(list + index * 4), level_record(c, p, ex.target), 1});
    }
    rows = std::uint32_t(std::int32_t(c.i16(lowest[0] + competition::club_count)));
    for (row = 0; std::int32_t(row) < std::int32_t(rows); ++row)
        for (std::uint8_t n = 0; n < ex.lowest_count; ++n) {
            hold(2);
            if (c.u8(k(callee::standing, 2 * n, {lowest[n], row}) + standing_mark) != 3) continue;
            hold(2);
            const auto standing = k(callee::standing, 2 * n + 1, {lowest[n], row});
            hold(2);
            k(callee::move_out, n, {object, c.u32(standing), level_record(c, p, ex.relegated_to), 1});
        }
    hold(2);
    k(callee::free_block, 1, {list});
}

void regroup(Cpu& c, const Profile& p, std::uint32_t object, bool optional) {
    const auto role = optional ? Role::sort_pass : Role::news_report;
    const auto& registers = optional ? levels_of(p).groups_optional : levels_of(p).groups;
    const guest::Frame frame(c, p.binding.entry(role), registers.frame, {.first_gpr = registers.first_gpr});
    const Calls k{c, p, role};
    const auto& py = pyramid_of(season_rules(c, p, object));
    const auto& g = optional ? py.groups_optional : py.groups;
    // The groups' records, read first; the list and the news item in the frame.
    std::array<std::uint32_t, 3> records{};
    for (std::uint8_t n = 0; n < g.group_count; ++n) records[n] = level_record(c, p, g.groups[n]);
    const auto list = frame.at(registers.list), item = frame.at(registers.item);
    const auto cap = std::int32_t(g.per_group) * g.group_count;
    const auto clubs = c.i32(c.toc(toc::club_count));  // read once
    std::uint32_t found = 0, record = 0;
    std::int32_t index = -1;  // the deal's, -1 before it
    // The original's r26-r31 at a call.
    const auto hold = [&] {
        for (unsigned n = 0; n < 6; ++n) {
            std::uint32_t value = 0;
            switch (registers.held[n]) {
            case GroupHeld::caller: continue;
            case GroupHeld::record: if (index < 0) continue; value = record; break;
            case GroupHeld::index: if (index < 0) continue; value = std::uint32_t(index); break;
            case GroupHeld::cursor: if (index < 0) continue; value = list + std::uint32_t(index) * 4; break;
            case GroupHeld::group_0: value = records[0]; break;
            case GroupHeld::group_1: value = records[1]; break;
            case GroupHeld::group_2: value = records[2]; break;
            case GroupHeld::found: value = found; break;
            case GroupHeld::cell: value = c.toc(registers.slot); break;
            }
            c.set(26 + n, value);
        }
    };
    auto club = c.u32(c.toc(toc::clubs));
    std::uint32_t at = 0;
    for (; std::int16_t(at) < clubs; ++at, club += club::size) {
        if (!g.news && std::int8_t(found) >= cap) break;
        const auto division = c.u32(club + club::division);
        bool member = false;
        for (std::uint8_t n = 0; n < g.group_count && !member; ++n) member = division == records[n];
        if (!member) continue;
        c.put32(list + std::uint32_t(std::int8_t(found)) * 4, club);
        ++found;
        if (g.news && std::int8_t(found) == cap) break;
    }
    hold();
    using Left = RegroupRegisters::Left;
    for (unsigned n = 0; n < 4; ++n) {
        const auto left = registers.sort[n];
        c.set(7 + n, left == Left::records ? c.u32(c.toc(comp::toc::records))
                     : left == Left::club_count ? c.toc(toc::club_count)
                     : left == Left::found ? found
                     : left == Left::index ? at
                     : club);
    }
    k(callee::qsort, 0, {list, comp::sext8(found), 4, c.toc(levels_of(p).regroup_order)});
    // Dealt in order. With news the original deals the whole capacity whatever it found (the rest of the list is
    // the frame's leftovers: a quirk, never reached with full divisions).
    const auto dealt = g.news ? cap : std::int32_t(std::int8_t(found));
    const auto news = c.toc(comp::toc::news);
    for (index = 0; std::int16_t(index) < dealt; ++index) {
        record = records[std::min<std::int32_t>(std::int16_t(index) / g.per_group, g.group_count - 1)];
        const auto entry = c.u32(list + std::uint32_t(index) * 4);
        if (g.news && c.u32(entry + club::division) != record) {
            hold();
            // The original's r4 at the call is the club (news on for it, 0x102cdbf0's second argument).
            if (std::int8_t(k(callee::news_enabled, 0, {c.u32(news), entry})) != 0) {
                hold();
                k(callee::news_start, 0, {item, 0x13, 0});
                hold();
                k(callee::news_field, 0, {item, 0, c.u32(c.u32(list + std::uint32_t(index) * 4))});
                hold();
                k(callee::news_field, 1, {item, 1, c.u32(record)});
                hold();
                k(callee::news_file, 0, {c.u32(news), item, c.u32(list + std::uint32_t(index) * 4)});
            }
        }
        c.put32(c.u32(list + std::uint32_t(index) * 4) + club::division, record);
    }
}

// ---- The English leagues' exchanges (PyramidExchange::english_conference: ENG_PRM.CPP 0x1052c190, 0x1052c420 and the end of its
// link_divisions 0x1052c770) -----------------------------------------------------------------------------------------------------
// The levels: 0 the Premier League, 1 the First, 2 the Second, 3 the Third Division, 4 the Conference. Like Serie A's exchange, each
// routine keeps the original's frame and its registers at its calls (a callee under 0x1049f780 reads leftover stack): the values the
// original holds in r16-r31 are set before each call. The several-places exchange (english_rules::several_places: the Third's
// +0xc3 or the Conference's +0xc0 above 1) is the port's, with ENG_PRM.CPP's old C++ as its reference; it runs at the original's
// call sites with the same registers.
namespace {
constexpr std::uint8_t premier = 0, first = 1, second = 2, third = 3, conference = 4;
constexpr std::uint8_t mark_promoted = 0, mark_champion = 5, mark_relegated = 3, mark_stays = 0xff, mark_reprieved = 0xfe;
constexpr std::int32_t ground_cell = -0x7ab8, nation_cell = -0x7a10, excluded_cell = -0x7a0c, remembered_cell = -0x4524;
constexpr std::uint32_t ground_of = 0x10103510, ground_test = 0x100f7cf0, refusal_news = 0x10452a60;

std::uint32_t cell(const Profile& p, std::uint8_t level) { return levels_of(p).levels[level]; }

// The rows of a league's table whose mark is `a` or `b`, in table order.
std::vector<std::uint32_t> rows_marked(Cpu& c, std::uint32_t league, std::uint8_t a, std::uint8_t b) {
    std::vector<std::uint32_t> rows;
    const auto standings = c.u32(league + league::standings);
    for (std::int32_t row = 0; row < c.i16(league + competition::club_count); ++row) {
        const auto mark = c.u8(standings + std::uint32_t(row) * league::standing_row + standing_mark);
        if (mark == a || mark == b) rows.push_back(std::uint32_t(row));
    }
    return rows;
}

// The club's ground against the Third Division's requirements (+0xe2 capacity, +0xe4 seats: the original's two calls, side
// effects included: a short ground is enlarged and paid for, inferred from DATA's 0x100f7cf0).
bool ground_accepted(Cpu& c, const Calls& k, std::uint32_t third_object, std::uint32_t club) {
    const auto grounds = c.toc(ground_cell);
    c.set({{4, club}, {5, grounds}});
    k(ground_of, 0, {c.u32(grounds)});
    c.set({{6, c.u32(c.u32(third_object + competition::record))}, {7, 1}, {4, comp::sext16(c.u16(third_object + 0xe4))},
           {5, comp::sext16(c.u16(third_object + 0xe2))}});
    return (k(ground_test, 0) & 0xff) != 0;
}

// The several-places exchange's Third Division side: its relegation rows, the best placed of which stay up one by one.
struct Reprieves {
    Cpu& c;
    const Calls& k;
    std::uint32_t third_object;
    std::size_t standing_site;
    std::vector<std::uint32_t> zone = rows_marked(c, third_object, mark_relegated, mark_relegated);
    std::size_t kept = 0;
    void reprieve() { c.put8(k(callee::standing, standing_site, {third_object, zone[kept++]}) + standing_mark, mark_reprieved); }
    void limit_to(std::size_t places) {
        while (zone.size() - kept > places) reprieve();
    }
};

void conference_promotion(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t mode, const Calls& k, std::size_t exchange_site) {
    const auto third_object = level_object(c, p, third), conference_object = level_object(c, p, conference);
    const auto refused = [&](std::uint32_t club) {
        k(refusal_news, 0, {third_object, level_record(c, p, conference), club, 0, 2});
    };
    if (english_rules::several_places(c, third_object, conference_object)) {
        // Every promotion candidate (the champion and the promoted) takes the ground test; one refused stays (0xff) and the best
        // placed relegated club of the Third stays up for him; more candidates than relegation places: the lowest stay, untested.
        const auto candidates = rows_marked(c, conference_object, mark_promoted, mark_champion);
        Reprieves places{c, k, third_object, 1};
        const auto wanted = std::min(candidates.size(), places.zone.size());
        places.limit_to(wanted);
        unsigned accepted = 0;
        for (std::size_t n = 0; n < candidates.size(); ++n) {
            const auto row = k(callee::standing, 0, {conference_object, candidates[n]});
            const auto club = c.u32(row);
            if (n < wanted && ground_accepted(c, k, third_object, club)) {
                ++accepted;
                continue;
            }
            c.put8(row + standing_mark, mark_stays);
            if (n >= wanted) continue;
            places.reprieve();
            refused(club);
        }
        if (accepted)
            k(callee::exchange, exchange_site, {object, third_object, conference_object, 1, mode, 0xffffffffu, 0xffffffffu});
        return;
    }
    // The original: the Conference's champion goes up when his ground passes, or nobody moves (the Third's last row stays up).
    const auto champion = c.u32(k(callee::standing, 0, {conference_object, 0}));
    if (!ground_accepted(c, k, third_object, champion)) {
        // The original's r23 (the object's register) holds the mark it stores while it calls; its epilogue restores the caller's.
        const auto caller_r23 = c.r(23);
        c.set(23, 0xfffffffeu);
        const auto last = k(callee::standing, 1, {third_object, comp::sext16(c.u16(third_object + competition::club_count)) - 1});
        c.put8(last + standing_mark, mark_reprieved);
        const auto row = k(callee::standing, 2, {conference_object, 0});
        c.set(5, row);
        k(refusal_news, 0, {third_object, level_record(c, p, conference), c.u32(row), 0, 2});
        c.set(23, caller_r23);
        return;
    }
    k(callee::exchange, exchange_site, {object, third_object, conference_object, 1, mode, 0xffffffffu, 0xffffffffu});
}

// 0x1052c190 (rank_pass_1): the Conference is not in the game. Its clubs (by the division id) are ranked (COMP_UTIL 0x104635b0,
// one wanted) and the best goes up behind the ground test; the Third's relegated go to the Conference's record.
void conference_champion(Cpu& c, const Profile& p, std::uint32_t object) {
    const guest::Frame frame(c, p.binding.entry(Role::rank_pass_1), 0xc0, {.first_gpr = 21});
    const Calls k{c, p, Role::rank_pass_1};
    const auto third_object = level_object(c, p, third);
    const auto total = c.toc(toc::club_count), records = c.toc(comp::toc::records);
    std::uint32_t self = object, count = 0, selected = 0;
    // The original's r21-r31: the object, the Third, the count, the list, and the cells it loaded.
    const auto hold = [&] {
        c.set({{21, self}, {22, third_object}, {23, count}, {24, selected}, {25, records}, {26, c.toc(cell(p, third))},
               {27, c.toc(cell(p, conference))}, {28, total}, {29, c.toc(comp::toc::success)}, {30, c.toc(toc::text)},
               {31, c.toc(p.binding.pool_slot)}});
    };
    hold();
    selected = k(callee::allocate_block, 0, {c.u32(total) * 4});
    if (!selected) {
        report(c, p, frame.at(0), Role::rank_pass_1, 0);
        return;
    }
    auto club = c.u32(c.toc(toc::clubs));
    const auto conference_id = c.i32(c.toc(cell(p, conference)));
    for (std::uint32_t index = 0; std::int16_t(index) < c.i32(total); ++index, club += club::size) {
        const auto division = c.u32(club + club::division);
        if (!division || c.i32(division) != conference_id) continue;
        c.put32(selected + std::uint32_t(std::int16_t(count)) * 4, club);
        ++count;
    }
    hold();
    if (std::int16_t(count) == 0) {
        k(callee::free_block, 0, {selected});
        report(c, p, frame.at(0), Role::rank_pass_1, 1);
        return;
    }
    k(callee::rank_clubs, 0, {selected, count, 1});
    const auto refused = [&](std::uint32_t club_row) {
        hold();
        k(refusal_news, 0, {third_object, level_record(c, p, conference), club_row, 0, 2});
    };
    if (english_rules::several_places(c, third_object, 0)) {
        // The port's: the Conference's best clubs in the list's order are the candidates.
        Reprieves places{c, k, third_object, 0};
        const auto candidates = std::min(places.zone.size(), std::size_t(std::uint16_t(count)));
        hold();
        places.limit_to(candidates);
        for (std::size_t n = 0; n < candidates; ++n) {
            const auto candidate = c.u32(selected + std::uint32_t(n) * 4);
            hold();
            if (ground_accepted(c, k, third_object, candidate)) {
                hold();
                k(callee::move_in, 0, {object, candidate, level_record(c, p, third), 1});
            } else {
                hold();
                places.reprieve();
                refused(candidate);
            }
        }
        for (std::int32_t row = 0; row < c.i16(third_object + competition::club_count); ++row) {
            hold();
            const auto entry = k(callee::standing, 1, {third_object, std::uint32_t(row)});
            if (c.u8(entry + standing_mark) == mark_relegated) {
                hold();
                k(callee::move_out, 0, {object, c.u32(entry), level_record(c, p, conference), 1});
            }
        }
        hold();
        k(callee::free_block, 1, {selected});
        return;
    }
    const auto best = c.u32(selected);
    if (!ground_accepted(c, k, third_object, best)) {
        self = 0xfffffffeu;  // the original's r21 holds the mark it stores
        hold();
        const auto last = k(callee::standing, 0, {third_object, comp::sext16(c.u16(third_object + competition::club_count)) - 1});
        c.put8(last + standing_mark, mark_reprieved);
        hold();
        k(refusal_news, 0, {third_object, c.u32(records) + c.u32(c.toc(cell(p, conference))) * record_size, best, 0, 2});
    } else {
        hold();
        k(callee::move_in, 0, {object, best, c.u32(records) + c.u32(c.toc(cell(p, third))) * record_size, 1});
        for (count = 0; std::int32_t(count) < c.i16(third_object + competition::club_count); ++count) {
            hold();
            if (c.u8(k(callee::standing, 1, {third_object, count}) + standing_mark) != mark_relegated) continue;
            hold();
            const auto entry = k(callee::standing, 2, {third_object, count});
            hold();
            k(callee::move_out, 0, {object, c.u32(entry), c.u32(records) + c.u32(c.toc(cell(p, conference))) * record_size, 1});
        }
    }
    hold();
    k(callee::free_block, 1, {selected});
}

// 0x1052c420 (rank_pass_2): the Conference is in the game. The nation's clubs in the leagues below it (not the five English
// divisions, not the excluded id) are ranked (three wanted); each one from a league not yet remembered goes up to the Conference
// and its league is remembered (three places, from TOC data -0x4524; a full list still promotes: a quirk of the original); the
// third remembered ends the pass. Then the Conference's relegated (row +0x40 = 3) go, in table order, to the remembered leagues.
void feeder_champions(Cpu& c, const Profile& p, std::uint32_t object) {
    const guest::Frame frame(c, p.binding.entry(Role::rank_pass_2), 0xb0, {.first_gpr = 16});
    const Calls k{c, p, Role::rank_pass_2};
    const auto conference_object = level_object(c, p, conference);
    const auto total = c.toc(toc::club_count), records = c.toc(comp::toc::records);
    // The remembered leagues (three words in the frame, from the TOC data: two words, then two halfwords).
    const auto remembered = frame.at(0x40), shipped = c.toc(remembered_cell);
    c.put32(remembered, c.u32(shipped));
    c.put32(remembered + 4, c.u32(shipped + 4));
    c.put16(remembered + 8, c.u16(shipped + 8));
    c.put16(remembered + 0xa, c.u16(shipped + 0xa));
    std::uint32_t index_reg = c.toc(nation_cell), slot_reg = c.toc(excluded_cell), cursor_reg = c.toc(cell(p, second)),
                  count_wide = c.toc(cell(p, third)), first_league = 0, count = 0, selected = 0;
    const auto hold = [&] {
        c.set({{16, index_reg}, {17, slot_reg}, {18, records}, {19, cursor_reg}, {20, count_wide}, {21, c.toc(cell(p, conference))},
               {22, c.toc(cell(p, first))}, {23, total}, {24, c.toc(cell(p, premier))}, {25, c.toc(toc::text)},
               {26, c.toc(p.binding.pool_slot)}, {27, object}, {28, first_league}, {29, conference_object}, {30, count},
               {31, selected}});
    };
    hold();
    selected = k(callee::allocate_block, 0, {c.u32(total) * 4});
    if (!selected) {
        report(c, p, frame.at(0), Role::rank_pass_2, 0);
        c.set(3, c.toc(comp::toc::success));
        return;
    }
    const auto id = [&](std::uint8_t level) { return c.i32(c.toc(cell(p, level))); };
    auto club = c.u32(c.toc(toc::clubs));
    for (std::uint32_t index = 0; std::int32_t(index) < c.i32(total); ++index, club += club::size) {
        const auto division = c.u32(club + club::division), nation = c.u32(club + club_nation);
        if (!division || !nation) continue;
        const auto league = c.i32(division);
        if (league == c.i32(c.toc(excluded_cell)) || league == id(premier) || league == id(first) || league == id(second) ||
            league == id(third) || league == id(conference))
            continue;
        if (c.i32(nation + nation_number) != c.i32(c.toc(nation_cell))) continue;
        c.put32(selected + std::uint32_t(std::int16_t(count)) * 4, club);
        ++count;
        if (!first_league) first_league = c.u32(club + club::division);
    }
    hold();
    if (std::int16_t(count) == 0) {
        k(callee::free_block, 0, {selected});
        return;
    }
    c.set(8, c.u32(c.toc(comp::toc::competitions)));  // the original's r8 since its entry: the competition table
    k(callee::rank_clubs, 0, {selected, count, 3});
    cursor_reg = selected;
    count_wide = comp::sext16(std::uint16_t(count));
    for (index_reg = 0; std::int32_t(index_reg) < std::int32_t(count_wide); ++index_reg, cursor_reg += 4) {
        const auto league = c.u32(c.u32(cursor_reg) + club::division);
        std::int8_t found = 0;
        for (; found < 3; ++found)
            if (league && league == c.u32(remembered + std::uint32_t(found) * 4)) break;
        if (found != 3) continue;
        for (slot_reg = 0; std::int8_t(slot_reg) < 3; ++slot_reg)
            if (c.u32(remembered + std::uint32_t(std::int8_t(slot_reg)) * 4) == 0) {
                c.put32(remembered + std::uint32_t(std::int8_t(slot_reg)) * 4, league);
                break;
            }
        hold();
        k(callee::move_in, 0, {object, c.u32(cursor_reg), c.u32(records) + c.u32(c.toc(cell(p, conference))) * record_size, 1});
        if (std::int8_t(slot_reg) == 2) break;
    }
    index_reg = 0;
    slot_reg = 0;
    for (; std::int32_t(index_reg) < c.i16(conference_object + competition::club_count) && std::int8_t(slot_reg) < 3; ++index_reg) {
        hold();
        if (c.u8(k(callee::standing, 0, {conference_object, index_reg}) + standing_mark) != mark_relegated) continue;
        hold();
        const auto row = k(callee::standing, 1, {conference_object, index_reg});
        const auto to = c.u32(remembered + std::uint32_t(std::int8_t(slot_reg)) * 4);
        ++slot_reg;
        hold();
        k(callee::move_out, 0, {object, c.u32(row), to, 1});
    }
    hold();
    k(callee::free_block, 1, {selected});
}
}
}

// The league engine's season driver (Rules::pyramid, Serie A): the rollover of a country's divisions that the top
// division runs in its new season. link_divisions (+0xb8), the exchange with a level the game does not play, the
// regional regroupings, and the parts of new_season around the driver's own season.
#include "league_engine_detail.hpp"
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
}

void begin_pyramid_season(Cpu& c, const Profile& p, std::uint32_t object, const Calls& k, std::size_t glue) {
    const auto& py = pyramid_of(season_rules(c, p, object));
    // Virtual +0xb8: this driver's link_divisions.
    k.virtual_call(0xb8, glue, {object, 1});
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
    const auto limited = optional ? py.limited_optional : py.limited;
    std::size_t site = optional ? 0 : py.limited_optional.size();
    for (const auto level : limited)
        k(callee::limit_club_byte, site++,
          {level_object(c, p, level), limit.value, limit.excluded, limit.included, limit.minimum});
    // The lower levels' new seasons (vt +0x10; only the optional level's first division is null-tested).
    for (std::size_t n = 0; n < py.seasons.size(); ++n) {
        // The original's r4 at the first: the competition table it loads the object from.
        if (n == 0 && p.binding.season_r4_table) c.set(4, c.u32(c.toc(comp::toc::competitions)));
        k.virtual_call(0x10, glue++, {level_object(c, p, py.seasons[n])});
    }
    if (!py.seasons_optional.empty() && level_object(c, p, py.seasons_optional[0]))
        for (std::size_t n = 0; n < py.seasons_optional.size(); ++n)
            k.virtual_call(0x10, glue + n, {level_object(c, p, py.seasons_optional[n])});
    glue += py.seasons_optional.size();
}

void link_divisions(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::link_divisions);
    const Calls k{c, p, Role::link_divisions};
    const auto& py = pyramid_of(season_rules(c, p, object));
    std::size_t glue = 0, exchanges = 0;
    const auto run = [&](std::span<const std::uint8_t> prepared, std::span<const Exchange> pairs) {
        for (const auto level : prepared) k.virtual_call(0xac, glue++, {level_object(c, p, level)});
        for (const auto& pair : pairs)
            k(callee::exchange, exchanges++,
              {object, level_object(c, p, pair.upper), level_object(c, p, pair.lower), pair.r6, 1, pair.r8, pair.r9});
    };
    run(py.prepared, py.exchanges);
    if (level_object(c, p, py.optional_level)) run(py.prepared_optional, py.exchanges_optional);
}

void exchange_with_unplayed(Cpu& c, const Profile& p, std::uint32_t object, bool optional) {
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
}

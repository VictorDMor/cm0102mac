// FIX_MAN.CPP block 3a: the clash checks (tools/fix_man_audit.py). 0x1048bea0 collects what a new fixture clashes with, 0x1048c360
// scans one day for one fixture. Native-first; frames as the original's because both routines call and 0x1048c360's prologue
// image is read later (stack contract: NATIONAL_TEAMS 0x102b9e50 at its sp+124, the import bridge 0x10bf7bbc), and its locals
// keep their offsets for the readers of the callees' stale bytes.
#include "fix_man.hpp"
#include "fix_man_adapter.hpp"
#include "fix_man_detail.hpp"

namespace cm::aot::fix_man {
// Routines of other FIX_MAN blocks reached with c.call until all blocks land (Claude converts them to direct calls): none.
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

constexpr std::uint32_t no_kind = 0xff;

std::uint32_t extend(std::int8_t value) { return std::uint32_t(std::int32_t(value)); }
std::uint32_t extend(std::int16_t value) { return std::uint32_t(std::int32_t(value)); }

// A DATE record in the guest: day (halfword, signed) at +0, year (halfword) at +2.
struct Date {
    std::int16_t day;
    std::uint16_t year;
};
// Whether date `a` is before date `b`. The original computes the day comparison with the idiom ((a ^ b) >> 1) - ((a ^ b) & b)
// and takes its sign bit, which is a < b for halfwords (checked over the whole range).
bool earlier(const Date& a, const Date& b) { return a.year < b.year || (a.year == b.year && a.day < b.day); }
}

std::uint32_t fixture_clashes(Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t code_address, std::uint32_t flag) {
    Frame frame(c, 0x1048bea0, 0x100, {.first_gpr = 23});
    const auto kinds = frame.at(0x5c), date = frame.at(0x3c), count = frame.at(0x38);
    // The registers the original holds: the arguments, the shared cells and (below) the kind count and the list.
    const auto held = [&](std::uint32_t kind_count, std::uint32_t list) {
        c.set({{23, object}, {24, match}, {25, code_address}, {26, flag}, {27, kind_count}, {28, detail::flag(c)}, {29, buffer(c)},
               {30, pool(c)}, {31, list}});
    };
    c.put32(count, 0);
    if (match == 0) {
        assertion(c, frame, 0x1048beec, 0xac, 0x54, 0xbde, {{23, object}, {24, 0}, {25, code_address}, {26, flag},
                                                          {28, detail::flag(c)}, {29, buffer(c)}, {30, pool(c)}});
        return 0;
    }
    if (code_address == 0) {
        assertion(c, frame, 0x1048bf4c, 0x8c, 0x4c, 0xbe3, {{23, object}, {24, match}, {25, 0}, {26, flag},
                                                          {28, detail::flag(c)}, {29, buffer(c)}, {30, pool(c)}});
        return 0;
    }
    c.put32(code_address, 0);
    // The kinds to look at: 0..6 always, then the fixture's competition, the clubs' competitions, the stadium's kind, the two
    // national team bytes and, for national sides, the clubs' league kinds; later duplicates become -1.
    for (std::uint32_t n = 0; n < clash::kinds_size; ++n) c.put8(kinds + n, no_kind);
    for (std::uint32_t n = 0; n < 7; ++n) c.put8(kinds + n, n);
    c.set({{3, c.u32(match + fixture::record)}, {4, match}});
    c.call(routine::competition_kind, 0x1048c010);
    const auto own_kind = c.r(3);
    c.put8(kinds + 7, own_kind);
    std::uint32_t used = 8;
    const auto add_kind = [&](std::uint32_t kind) { c.put8(kinds + used++, kind); };
    for (const auto side : {fixture::home, fixture::away}) {
        const auto club = c.u32(match + side);
        if (club == 0) continue;
        const auto link = c.u32(club + clash::club::link);
        if (link == 0) continue;
        c.set({{3, link}, {4, 0}});
        c.call(routine::competition_kind, side == fixture::home ? 0x1048c03c : 0x1048c064);
        add_kind(c.r(3));
    }
    if (c.u32(match + clash::field::stadium) != 0) {
        c.set(3, c.u32(match + clash::field::stadium));
        c.call(clash::routine::stadium_kind, 0x1048c084);
        add_kind(c.r(3));
    }
    c.link(0x1048c09c);
    add_kind(national_team_byte(c, c.u32(match + fixture::home)));
    c.link(0x1048c0b4);
    add_kind(national_team_byte(c, c.u32(match + fixture::away)));
    // A fixture of another competition than the club world championship's, of the kinds 3 and 5, is not asked for the extra pass.
    if (c.u32(match + fixture::competition_id) != c.u32(c.toc(clash::cell::club_world_cup)) &&
        (std::int8_t(own_kind) == 3 || std::int8_t(own_kind) == 5))
        flag = 0;
    c.set(3, c.u32(match + fixture::home));
    c.call(clash::routine::club_is_national, 0x1048c0f8);
    if (std::int8_t(c.r(3)) != 0) {
        c.set(3, c.u32(match + fixture::home));
        c.call(clash::routine::club_kind, 0x1048c108);
        add_kind(c.r(3));
        c.set(3, c.u32(match + fixture::away));
        c.call(clash::routine::club_kind, 0x1048c120);
        add_kind(c.r(3));
    }
    // Each kind keeps its first place.
    const auto total = std::int8_t(used);
    for (std::int32_t first = 0; first < total - 1; ++first)
        for (std::int32_t later = first + 1; later < total; ++later)
            if (c.i8(kinds + first) > -1 && c.i8(kinds + first) == c.i8(kinds + later)) c.put8(kinds + later, no_kind);
    c.set(3, 0x10);
    c.call(routine::allocate, 0x1048c1a8);
    const auto list = c.r(3);
    if (list != 0) {
        c.set(3, list);
        c.call(list::construct, 0x1048c1b4);
    } else {
        assertion(c, frame, 0x1048c1d0, 0x6c, 0x44, 0xc1c, {{23, object}, {24, match}, {25, code_address}, {26, flag}, {27, used},
                                                          {28, detail::flag(c)}, {29, buffer(c)}, {30, pool(c)}, {31, 0}});
        return 0;
    }
    c.set({{3, date}, {4, extend(std::int16_t(c.u16(match + fixture::day)))}, {5, c.u16(match + fixture::year)}});
    c.call(clash::routine::make_date, 0x1048c228);
    const auto scan = [&](std::int32_t days, std::uint32_t after) {
        held(used, list);
        c.link(after);
        scan_clashes(c, object, match, count, list, kinds, used, date, std::uint32_t(days));
    };
    if (std::int8_t(c.u8(match + clash::field::level)) < 0x17) {
        if (std::int8_t(flag) != 0) scan(-2, 0x1048c264);
        scan(-1, 0x1048c288);
    }
    scan(0, 0x1048c2ac);
    scan(1, 0x1048c2d0);
    if (std::int8_t(flag) != 0) scan(-2, 0x1048c2fc);
    const auto found = c.u32(count);
    if (found != 0) {
        c.put32(code_address, found);
        return list;
    }
    c.set({{3, list}, {4, 1}});
    c.call(list::destroy, 0x1048c314);
    c.set({{3, c.u32(c.toc(clash::cell::hooks))}, {4, match}});
    c.call(clash::routine::national_free, 0x1048c324);
    if (std::int8_t(c.r(3)) == 0) c.put32(code_address, clash::code::no_neighbour);
    return 0;
}

void scan_clashes(Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t code_address, std::uint32_t found, std::uint32_t kinds,
                  std::uint32_t kind_count, std::uint32_t date, std::uint32_t offset) {
    // The saved registers r13-r31 and the locals at the original's offsets: NATIONAL_TEAMS and the import bridge read this image.
    Frame frame(c, 0x1048c360, 0x110, {.first_gpr = 13});
    c.put32(frame.at(0x128), object);  // the caller's parameter slot, read at the list lookup below
    // The original reads r20 and r21 without setting them when a club has no nation: the caller's values.
    const auto caller_r20 = c.r(20), caller_r21 = c.r(21);
    const auto step = std::int8_t(offset);
    const auto home = [&] { return c.u32(match + fixture::home); };
    const auto away = [&] { return c.u32(match + fixture::away); };

    c.set(3, home());
    c.call(clash::routine::club_is_national, 0x1048c3b0);
    const auto national = c.r(3);
    const auto home_nation = c.u32(home() + clash::club::nation);
    std::uint32_t home_side = caller_r21;
    if (home_nation != 0) {
        c.set(3, home_nation);
        c.call(clash::routine::national_side, 0x1048c3cc);
        home_side = c.r(3);
    }
    const auto away_nation = c.u32(away() + clash::club::nation);
    std::uint32_t away_side = caller_r20;
    if (away_nation != 0) {
        c.set(3, away_nation);
        c.call(clash::routine::national_side, 0x1048c3e8);
        away_side = c.r(3);
    }
    c.set({{3, frame.at(0x78)}, {4, date}, {5, extend(step)}});
    c.call(clash::routine::add_days, 0x1048c3fc);
    const Date today{c.i16(frame.at(0x78)), c.u16(frame.at(0x7a))};
    c.put16(frame.at(0x88), std::uint16_t(today.day));
    c.put16(frame.at(0x8a), today.year);
    c.put8(frame.at(0x8c), c.u8(frame.at(0x7c)));

    // Leaving the scan with the code at least `floor`.
    const auto raise = [&](std::int32_t floor) {
        if (c.i32(code_address) < floor) c.put32(code_address, std::uint32_t(floor));
    };
    // Whether the fixture's competition belongs to the nation in a TOC cell.
    const auto competition_of = [&](std::int32_t cell) {
        const auto competition = c.u32(match + fixture::record);
        if (competition == 0) return false;
        const auto record = c.u32(competition + competition_object::record);
        return record != 0 && c.u32(record + competition_record::nation) == c.u32(c.toc(cell));
    };
    // The DATE record of day `day` of month `month` of the scan's year, held at `out` in the frame (and its second word
    // copied to `copy`+4 as the original does: the stale word it reads there is part of the contract).
    const auto date_in_year = [&](std::uint32_t out, std::uint32_t day, std::uint32_t month, std::uint32_t copy, std::uint32_t after) {
        c.set({{3, out}, {4, day}, {5, month}, {6, today.year}, {7, 0xffffffff}});
        c.call(clash::routine::date_of, after);
        const auto record = c.r(3);
        const auto first = c.u32(record), second = c.u32(record + 4);
        c.put32(copy, first);
        c.put32(copy + 4, second);
        return Date{c.i16(copy), c.u16(copy + 2)};
    };

    if (c.u8(match + clash::field::level) == 1 && step != 0) return;
    if (step == 0) {
        // Christmas Day (25 November in the original's month numbering): the day is kept apart unless its competition is
        // the holiday nation's.
        const auto day = date_in_year(frame.at(0x70), 0x19, 0xb, frame.at(0x50), 0x1048c448);
        if (day.year == today.year && day.day == today.day && !competition_of(clash::cell::holiday_nation)) {
            raise(clash::code::blocked);
            return;
        }
        if (competition_of(clash::cell::rest_nation)) {
            c.set(3, frame.at(0x88));
            c.call(clash::routine::weekday, 0x1048c508);
            if (std::int16_t(c.r(3)) == 6) {
                raise(clash::code::blocked);
                return;
            }
        }
        if (competition_of(clash::cell::summer_nation)) {
            const auto first = date_in_year(frame.at(0x68), 10, 3, frame.at(0x48), 0x1048c578);
            if (earlier(first, today)) {
                const auto second = date_in_year(frame.at(0x60), 0x14, 3, frame.at(0x40), 0x1048c5e8);
                if (earlier(today, second)) {
                    raise(clash::code::blocked);
                    return;
                }
            }
        }
    }
    const auto nations = c.u32(c.toc(national_team::nations));
    const auto calendar = nations + c.u32(c.toc(clash::cell::calendar_nation)) * national_team::nation_size;
    if (c.u32(home() + clash::club::nation) == calendar || c.u32(away() + clash::club::nation) == calendar) {
        const auto day = date_in_year(frame.at(0x58), 0x11, 4, frame.at(0x38), 0x1048c6ac);
        if (day.year == today.year && day.day == today.day && step == 0) {
            raise(clash::code::blocked);
            return;
        }
    }

    c.put32(frame.at(0xb4), extend(std::int8_t(kind_count)));
    c.put8(frame.at(0xb0), 0);
    // The registers r24 and r25 the original holds at a list lookup: the kind count and the date, then the previous list and
    // the 0 that ended its scan; r31 is the index of the kind.
    std::uint32_t held_24 = kind_count, held_25 = date;
    std::uint32_t held_31 = 0;
    // The registers the original holds while it examines `item` of `list` (the assertion's report saves them).
    const auto held = [&](std::uint32_t item, std::uint32_t list) {
        c.set({{13, c.toc(clash::cell::special_competition)}, {14, buffer(c)}, {15, match}, {16, code_address}, {17, found},
               {18, kinds}, {19, offset}, {20, away_side}, {21, home_side}, {22, away_nation}, {23, home_nation}, {24, item},
               {25, list}, {26, c.toc(clash::cell::special_link)}, {27, c.toc(clash::cell::hooks)},
               {28, c.toc(toc::competitions)}, {29, pool(c)}, {30, national}, {31, held_31}});
    };
    // The fixture `item` of a day against the fixture `match`.
    const auto examine = [&](std::uint32_t item, std::uint32_t list, std::int8_t kind_byte) {
        const auto item_home = c.u32(item + fixture::home);
        if (item_home == 0 || home() == 0 || away() == 0) {
            held(item, list);
            assertion(c, frame, 0x1048c7b8, 0x90, 0x80, 0xcc7, {});
            c.set(3, 0xffffffff);
            c.call(clash::routine::exit_game, 0x1048c800);
            return;
        }
        using clash::field::level;
        using clash::field::score;
        using clash::field::side_away;
        using clash::field::side_home;
        const auto item_away = [&] { return c.u32(item + fixture::away); };
        const auto side = [&](std::uint32_t base, std::uint32_t field) { return c.i8(base + field); };
        // A clash with a fixture not played: copies it into the result (or flags a played one) and takes its level in the code.
        const auto append = [&](std::uint32_t after) { c.set({{3, found}, {4, item}, {5, fixture::size}}); c.call(list::append, after); };
        const auto played = [&] {
            if (side(item, score) == -1) return false;
            c.put32(code_address, clash::code::played);
            return true;
        };
        const auto take_level = [&] {
            const std::int32_t value = c.i8(item + level);
            if (value > c.i32(code_address)) c.put32(code_address, std::uint32_t(value));
        };
        // The same pair of clubs (and sides) meet in both fixtures.
        if ((item_home == home() && side(item, side_home) == side(match, side_home)) ||
            (item_home == away() && side(item, side_home) == side(match, side_away)) ||
            (item_away() == home() && side(item, side_away) == side(match, side_home)) ||
            (item_away() == away() && side(item, side_away) == side(match, side_away))) {
            if (played()) return;
            append(0x1048c8b4);
            take_level();
            return;
        }
        // A club plays in both, as another side of it.
        if ((step == 0 && item_home == home() && side(item, side_home) != side(match, side_home)) ||
            (item_home == away() && side(item, side_home) != side(match, side_away)) ||
            (item_away() == home() && side(item, side_away) != side(match, side_home)) ||
            (item_away() == away() && side(item, side_away) != side(match, side_away))) {
            if (played()) return;
            append(0x1048c984);
            if (c.u8(match + fixture::day_slot) == c.u8(item + fixture::day_slot)) {
                if (c.i32(code_address) == 0) c.put32(code_address, clash::code::shared_day);
                return;
            }
            if (c.u8(item + level) == 1 && c.u8(match + level) == 1) return;
            if (c.i32(code_address) == 0) c.put32(code_address, c.u8(item + level) == 1 ? clash::code::soft : clash::code::shared_day);
            return;
        }
        // The same stadium in both fixtures (neither of the cup's).
        const auto stadium = c.u32(item + clash::field::stadium);
        const auto cup = c.u32(c.toc(clash::cell::cup_id));
        if (step == 0 && stadium != 0 && c.u32(match + clash::field::stadium) == stadium && c.u32(item + fixture::competition_id) != cup &&
            c.u32(match + fixture::competition_id) != cup) {
            if (played()) return;
            append(0x1048ca6c);
            if (c.u8(match + fixture::day_slot) == c.u8(item + fixture::day_slot)) {
                if (c.u8(item + level) == 1) {
                    if (c.i32(code_address) < 1) c.put32(code_address, clash::code::soft);
                } else if (c.i32(code_address) == 0) {
                    c.put32(code_address, clash::code::shared_day);
                }
                return;
            }
            if (c.u8(item + level) == 1 && c.u8(match + level) == 1) return;
            if (c.i32(code_address) == 0) c.put32(code_address, c.u8(item + level) == 1 ? clash::code::soft : clash::code::shared_day);
            return;
        }
        // The competition `competition_id`'s callback (the competition objects by id, the callback in the object's virtual slot)
        // asked about (first, second); false when there is no object.
        const auto callback = [&](std::uint32_t competition_id, std::uint32_t first, std::uint32_t second, std::uint32_t after) {
            const auto table = c.u32(c.toc(toc::competitions));
            if (table == 0) return false;
            const auto object = c.u32(table + (competition_id << 2));
            if (object == 0) return false;
            c.set({{12, c.u32(c.u32(object) + clash::callback_slot)}, {3, object}, {4, first}, {5, second}});
            c.call(clash::routine::glue, after);
            c.set(2, c.u32(frame.at(0x14)));
            return std::int8_t(c.r(3)) != 0;
        };
        const auto rated = [&](std::uint32_t first, std::uint32_t second) {
            return c.i16(first + clash::club::rating) > clash::club::rating_limit ||
                   c.i16(second + clash::club::rating) > clash::club::rating_limit;
        };
        // The hooks object does not call the competition record national-busy, and the day offset is below 2.
        const auto free_neighbour = [&](std::uint32_t competition_record, std::uint32_t after_busy, std::uint32_t after_absolute) {
            c.set({{3, c.u32(c.toc(clash::cell::hooks))}, {4, competition_record}});
            c.call(clash::routine::national_busy, after_busy);
            if (std::int8_t(c.r(3)) != 0) return false;
            c.set(3, extend(step));
            c.call(clash::routine::absolute, after_absolute);
            return std::int32_t(c.r(3)) < 2;
        };
        // A club fixture whose club is the national side's neighbour, or an item with a national side in it: a clash when the
        // rated clubs' competition callback says so.
        const bool with_national =
            std::int8_t(national) == 0 && free_neighbour(c.u32(item + fixture::record), 0x1048cb20, 0x1048cb30) &&
            (kind_byte == 0 || kind_byte == 1) && std::int8_t(c.u8(match + level)) < 5 && item_home == home_side;
        if (with_national || item_home == away_side || item_away() == home_side || item_away() == away_side) {
            if (!rated(home(), away())) return;
            if (!callback(c.u32(match + fixture::competition_id), match, item, 0x1048cbe0)) return;
            if (played()) return;
            append(0x1048cc18);
            take_level();
            return;
        }
        // A fixture of the special competition against a club linked to the base league: blocked, or a clash.
        const auto special = c.u32(c.toc(clash::cell::special_competition));
        const auto base = c.u32(c.toc(clash::cell::special_link));
        const auto linked = [&](std::uint32_t club) {
            const auto link = c.u32(club + clash::club::link);
            return link != 0 && c.u32(link) == base;
        };
        if (c.u32(item + fixture::competition_id) == special && (linked(home()) || linked(away()))) {
            c.put32(code_address, clash::code::blocked);
            return;
        }
        if (c.u32(match + fixture::competition_id) == special && (linked(item_home) || linked(item_away()))) {
            append(0x1048cce4);
            take_level();
            return;
        }
        // The same for a national side's fixture and a club's, from the club's nations.
        if (std::int8_t(national) != 0 && free_neighbour(c.u32(match + fixture::record), 0x1048cd14, 0x1048cd24) && kind_byte != 0 &&
            kind_byte != 1) {
            const auto first = c.u32(item_home + clash::club::nation);
            bool shared = first == home_nation;
            std::uint32_t second = 0;
            if (!shared) {
                second = c.u32(item_away() + clash::club::nation);
                shared = second == home_nation || first == away_nation || second == away_nation;
            }
            if (!shared || !rated(item_home, item_away()) || std::int8_t(c.u8(item + level)) >= 5) return;
            if (!callback(c.u32(item + fixture::competition_id), item, match, 0x1048cdd4)) return;
            if (played()) return;
            append(0x1048ce0c);
            take_level();
        }
    };
    for (std::int32_t index = 0; index < std::int8_t(kind_count); c.put8(frame.at(0xb0), ++index)) {
        const auto kind = c.i8(kinds + std::uint32_t(index));
        if (kind == -1) continue;
        held_31 = extend(std::int8_t(index));
        c.put8(frame.at(0xb1), 0);
        for (std::uint32_t slot = 0; slot <= 2; c.put8(frame.at(0xb1), ++slot)) {
            // The season store's file calls (re-targeting a year) see every register the original holds here, r13-r23 included.
            c.set({{13, c.toc(clash::cell::special_competition)}, {14, buffer(c)}, {15, match}, {16, code_address}, {17, found},
                   {18, kinds}, {19, offset}, {20, away_side}, {21, home_side}, {22, away_nation}, {23, home_nation}});
            c.set({{24, held_24}, {25, held_25}, {26, c.toc(clash::cell::special_link)}, {27, c.toc(clash::cell::hooks)},
                   {28, c.toc(toc::competitions)}, {29, pool(c)}, {30, national}, {31, held_31}});
            c.link(0x1048c764);
            const auto list = season_list(c, c.u32(frame.at(0x128)), today.year, std::uint16_t(today.day), slot, extend(kind));
            held_25 = list;
            if (list == 0) continue;
            c.put32(list + list::cursor, c.u32(list + list::head));
            for (;;) {
                c.set(3, list);
                c.call(list::next, 0x1048ce2c);
                const auto item = c.r(3);
                if (item == 0) break;
                examine(item, list, std::int8_t(c.i8(kinds + std::uint32_t(index))));
            }
            held_24 = 0;
        }
    }
}
}

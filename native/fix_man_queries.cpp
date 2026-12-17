// FIX_MAN.CPP block 1b: the fixture queries (tools/fix_man_audit.py). Each walks the season store (block 1a's season_list) over
// dates, slots and competition kinds and tests the fixtures of each list: copying them to another list, finding the nearest one
// to a date, or asking whether a date holds one. Native-first; frames only where a call, an assertion or the stack contract needs
// the original's (fix_man.hpp).
//
// A list iteration, season_list and national_team_byte call their C++ owners directly.
#include "fix_man.hpp"
#include "fix_man_adapter.hpp"
#include "fix_man_detail.hpp"
#include <array>

namespace cm::aot::fix_man {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
namespace field = query::fixture_field;

constexpr std::uint32_t none = 0xffffffff;  // the "any" value of every filter word
constexpr std::uint32_t fixture_bytes = fixture::size;

std::int32_t sext8(std::uint32_t value) { return std::int8_t(value); }
std::int32_t sext16(std::uint32_t value) { return std::int16_t(value); }

// The competition record object `competition` names (COMP.CPP's records: competition_record_size bytes each, by id).
std::uint32_t record_of(Cpu& c, std::uint32_t competition) {
    return c.u32(c.toc(toc::records)) + competition * competition_record_size;
}
std::uint32_t club_record(Cpu& c, std::uint32_t club) { return c.u32(c.toc(toc::clubs)) + club * club_record_size; }

// COMP.CPP's kind of a competition record (a signed byte in r3, returned whole), called from `after`.
std::uint32_t kind_of_record(Cpu& c, std::uint32_t record, std::uint32_t after) {
    c.set({{3, record}, {4, 0}});
    c.call(routine::competition_kind, after);
    return c.r(3);
}
// A club routine of one argument (the club record), called from `after`: its result register.
std::uint32_t club_call(Cpu& c, std::uint32_t target, std::uint32_t record, std::uint32_t after) {
    c.set(3, record);
    c.call(target, after);
    return c.r(3);
}

// A game list's cursor goes to its first node, then each next() gives an item until 0.
void rewind(Cpu& c, std::uint32_t list) { c.put32(list + list::cursor, c.u32(list + list::head)); }
using record_list::next_item;
// A copy of the fixture appended to `list`; whether it could be made.
bool append_copy(Cpu& c, std::uint32_t list, std::uint32_t item, std::uint32_t after) {
    c.set({{3, list}, {4, item}, {5, fixture_bytes}});
    c.call(list::append, after);
    return c.r(3) != 0;
}

// These two sites reload the text pool and message buffer between calls.
// The extra loads also put the last two returns beyond the standard
// assertion sequence. The dialogue can save both links in a guest frame.
void neighbour_copy_failure(Cpu& c, const Frame& frame, bool forward, Registers registers) {
    c.set(registers);
    const auto name = frame.at(forward ? 0x74 : 0x54);
    const auto extension = frame.at(forward ? 0x40 : 0x38);
    c.set({{3, pool(c) + pool_offset::unit_name}, {4, 0}, {5, 0}, {6, name}, {7, extension}});
    c.call(0x10739890, forward ? 0x1048b980 : 0x1048bcf8);
    c.call(0x10768810, forward ? 0x1048b984 : 0x1048bcfc);
    c.set({{4, pool(c)}, {5, c.r(3)}});
    c.set(3, buffer(c));
    c.set({{6, name}, {4, c.r(4) + pool_offset::version_format}, {7, extension}, {8, forward ? 0xa53u : 0xaf4u}});
    c.call(0x1077b720, forward ? 0x1048b9a4 : 0x1048bd1c);
    c.set({{3, pool(c)}, {5, 0}});
    c.set(4, buffer(c));
    c.set(3, c.r(3) + pool_offset::error);
    c.call(0x10769b60, forward ? 0x1048b9b8 : 0x1048bd30);
    const auto success = flag(c);
    c.set({{4, success}, {0, 0}, {3, c.r(23)}});
    c.put8(success, 0);
}

// Whether one of the two clubs is the fixture's home or away club (a filter of -1 accepts every fixture).
bool club_plays(Cpu& c, std::uint32_t item, std::uint32_t club) {
    return club == none || club == c.u32(item + fixture::home_id) || club == c.u32(item + fixture::away_id);
}
// The round filter of a fixture: a window [from, to] of the signed halfword round, exactly `from` when `to` is -1, any for -1.
bool round_in(Cpu& c, std::uint32_t item, std::uint32_t from, std::uint32_t to) {
    if (from == none) return true;
    const auto round = sext16(c.u16(item + fixture::round));
    if (to == none) return std::int32_t(from) == round;
    return !(std::int32_t(from) > round) && std::int32_t(to) >= round;
}
}

// 0x1048a2a0: the fixtures of one date (year, day, slot) in the competition's kind list that match the competition id, the round
// halfword and the stage byte (+0x42), copied to the target list; how many.
std::uint32_t copy_day_fixtures(Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t day, std::uint32_t slot,
                                std::uint32_t competition, std::uint32_t round, std::uint32_t stage, std::uint32_t target) {
    Frame frame(c, 0x1048a2a0, 0x90, {.first_gpr = 21});
    std::uint32_t kind = 0;
    if (competition != none) kind = kind_of_record(c, record_of(c, competition), 0x1048a2fc);
    c.link(0x1048a31c);
    const auto list = season_list(c, object, year, day, slot, kind);
    std::uint32_t count = 0;
    if (list == 0) return 0;
    rewind(c, list);
    while (const auto item = next_item(c, list, 0x1048a410)) {
        if (competition != none && competition != c.u32(item + fixture::competition_id)) continue;
        if (round != none && std::int32_t(round) != sext16(c.u16(item + fixture::round))) continue;
        if (sext8(stage) != -2 && sext8(c.u8(item + field::stage)) != sext8(stage)) continue;
        if (!append_copy(c, target, item, 0x1048a3a0)) {
            assertion(c, frame, 0x1048a3bc, 0x40, 0x38, 0x633,
                      {{21, object}, {22, year}, {23, day}, {24, list}, {25, std::uint32_t(sext8(stage))}, {26, competition},
                       {27, round}, {28, target}, {29, count}, {30, buffer(c)}, {31, pool(c)}});
            return count;
        }
        ++count;
    }
    return count;
}

// 0x1048aea0: searching from a date (year, day, slot cells) backward (direction 0) or forward (any other signed byte) for the
// fixture of the competition, round and clubs given (each -1 for any); the fixture, with the cells set to its date, or 0 when
// none is found within 5 years. `club_b` is the ninth argument, a word of the caller's parameter area.
std::uint32_t find_fixture_near(Cpu& c, std::uint32_t object, std::uint32_t year_cell, std::uint32_t day_cell, std::uint32_t slot_cell,
                                std::uint32_t direction, std::uint32_t competition, std::uint32_t round, std::uint32_t club_a,
                                std::uint32_t club_b) {
    Frame frame(c, 0x1048aea0, 0x80, {.first_gpr = 17});
    std::int32_t year = sext16(c.u16(year_cell)), day = sext16(c.u16(day_cell));
    std::uint32_t slot = c.u8(slot_cell);
    const auto kind = kind_of_record(c, record_of(c, competition), 0x1048af00);
    const bool forward = sext8(direction) != 0;
    // One date's list: the first fixture that matches, with the cells set to its date.
    const auto search = [&](std::uint32_t after_list, std::uint32_t after_next) -> std::uint32_t {
        const auto year16 = std::uint32_t(year) & 0xffff, day16 = std::uint32_t(day) & 0xffff;
        c.link(after_list);
        const auto list = season_list(c, object, year16, day16, slot & 0xff, kind);
        if (list == 0) return 0;
        rewind(c, list);
        while (const auto item = next_item(c, list, after_next)) {
            if (competition != none && competition != c.u32(item + fixture::competition_id)) continue;
            if (round != none && std::int32_t(round) != sext16(c.u16(item + fixture::round))) continue;
            if (!club_plays(c, item, club_a) || !club_plays(c, item, club_b)) continue;
            c.put16(day_cell, day16);
            c.put16(year_cell, year16);
            c.put8(slot_cell, slot);
            return item;
        }
        return 0;
    };
    if (forward) {
        for (;;) {
            for (; sext16(day) < 0x16e; ++day) {
                for (; sext16(slot) < 3; ++slot)
                    if (const auto item = search(0x1048af34, 0x1048afec)) return item;
                slot = 0;
            }
            ++year;
            day = 0;
            if (sext16(year) - std::int32_t(c.u16(year_cell)) >= 5) return 0;
        }
    }
    for (;;) {
        for (; sext16(day) >= 0; --day) {
            for (; sext16(slot) >= 0; --slot)
                if (const auto item = search(0x1048b064, 0x1048b118)) return item;
            slot = 2;
        }
        --year;
        day = 0x16d;
        if (sext16(c.u16(year_cell)) - sext16(year) >= 5) return 0;
    }
}

// 0x1048d460: whether the date record (halfword day, halfword year) holds a fixture of the competition in any slot of the
// manager's first object (assertion 0xe88 for a null date); a negative competition has none.
bool date_has_competition(Cpu& c, std::uint32_t date, std::uint32_t competition) {
    Frame frame(c, 0x1048d460, 0x80, {.first_gpr = 26});  // before the test, as the original's prologue
    if (std::int32_t(competition) < 0) return false;
    const auto kind = kind_of_record(c, record_of(c, competition), 0x1048d4a4);
    if (date == 0) {
        assertion(c, frame, 0x1048d4d0, 0x40, 0x38, 0xe88,
                  {{26, kind}, {27, buffer(c)}, {28, pool(c)}, {29, date}, {30, competition}, {31, c.toc(toc::manager)}});
        return false;
    }
    static constexpr struct { std::uint32_t after_list, after_next; } sites[3] = {
        {0x1048d534, 0x1048d56c}, {0x1048d590, 0x1048d5c8}, {0x1048d5ec, 0x1048d624}};
    for (std::uint32_t slot = 0; slot < 3; ++slot) {
        const auto day = c.u16(date), year = c.u16(date + 2);
        c.link(sites[slot].after_list);
        const auto list = season_list(c, c.u32(c.toc(toc::manager)), year, day, slot, kind);
        if (list == 0) continue;
        rewind(c, list);
        while (const auto item = next_item(c, list, sites[slot].after_next))
            if (c.u32(item + fixture::competition_id) == competition) return true;
    }
    return false;
}

// 0x1048d650: whether (year, day) in the season object holds a fixture whose stadium word (+0x18) is `stadium`, in the lists of
// competition kinds 0..7 and the stadium's own kind (once each), for slot `slot` or, -1, all three.
bool date_has_stadium_fixture(Cpu& c, std::uint32_t object, std::uint32_t stadium, std::uint32_t day, std::uint32_t year,
                              std::uint32_t slot) {
    Frame frame(c, 0x1048d650, 0x80, {.first_gpr = 19});  // before the test, as the original's prologue
    if (stadium == 0) return false;
    // The kinds to look in: 0..7 and the stadium's; a kind already in the list is dropped from the later place (-1).
    std::array<std::uint8_t, 9> kinds{0, 1, 2, 3, 4, 5, 6, 7, 0};
    kinds[8] = std::uint8_t(club_call(c, query::routine::stadium_kind, stadium, 0x1048d744));
    for (unsigned i = 0; i < 8; ++i)
        for (unsigned j = i + 1; j < 9; ++j)
            if (sext8(kinds[i]) > -1 && sext8(kinds[i]) == sext8(kinds[j])) kinds[j] = 0xff;
    const std::uint32_t first = sext8(slot) == -1 ? 0 : slot, last = sext8(slot) == -1 ? 2 : slot;
    for (const auto kind : kinds) {
        if (sext8(kind) == -1) continue;
        for (std::uint32_t at = first; sext8(at) <= sext8(last); ++at) {
            c.link(0x1048d824);
            const auto list = season_list(c, object, year, day, at & 0xff, kind);
            if (list == 0) continue;
            rewind(c, list);
            while (const auto item = next_item(c, list, 0x1048d864)) {
                const auto word = c.u32(item + field::stadium);
                if (word != 0 && word == stadium) return true;
            }
        }
    }
    return false;
}

// 0x1048b180: the fixtures from (day, year) to (end_day, end_year) of the kinds a club or competition plays in (the club's
// league kinds, or the competition's one), filtered by the stage byte (+0x42; -2 any), the club (either side, with the side
// byte +0x40/+0x41 when `side` is not -1) and the competition, appended as copies to `target` (none for 0: count only); how
// many. `stage` and `side` are the bytes of the caller's parameter area at +0x3b and +0x3f.
std::uint32_t copy_range_fixtures(Cpu& c, std::uint32_t object, std::uint32_t day, std::uint32_t year, std::uint32_t end_day,
                                  std::uint32_t end_year, std::uint32_t club, std::uint32_t target, std::uint32_t competition,
                                  std::uint32_t stage, std::uint32_t side) {
    // Its prologue image is read later by the import bridge 0x10bf7bbc (stack contract), and the kinds are kept at sp+0x40.
    Frame frame(c, 0x1048b180, 0xc0, {.first_gpr = 13});
    const auto kinds = frame.at(0x40);
    // The registers the original's prologue sets (the stage and side bytes load from the parameter area): the kind queries'
    // callees save r30 and r31 below their frames, where a later news item's padding copies them (note_clash).
    c.set({{15, end_year}, {16, end_day}, {26, object}, {27, club}, {28, target}, {29, competition}, {30, stage}, {31, side}});
    std::uint32_t kind_count = 0;
    if (club == none) {
        if (std::int32_t(competition) > -1) {
            c.put8(kinds, kind_of_record(c, record_of(c, competition), 0x1048b2f0));
            kind_count = 1;
        }
    } else if (sext8(club_call(c, query::routine::club_is_national, club_record(c, club), 0x1048b1e8)) != 0) {
        c.put8(kinds, 0);
        c.put8(kinds + 1, 1);
        kind_count = 2;
    } else {
        for (unsigned n = 0; n < 6; ++n) c.put8(kinds + n, 2 + n);
        c.put8(kinds + 6, club_call(c, query::routine::club_kind, club_record(c, club), 0x1048b244));
        c.link(0x1048b254);
        c.put8(kinds + 7, national_team_byte(c, club_record(c, club)));
        kind_count = 8;
        // A kind that a later one repeats is dropped from the earlier place.
        for (unsigned i = 0; i < 7; ++i)
            for (unsigned j = i + 1; j < 8; ++j)
                if (sext8(c.u8(kinds + i)) == sext8(c.u8(kinds + j))) {
                    c.put8(kinds + i, 0xff);
                    break;
                }
    }
    std::uint32_t count = 0, slot = 0;
    // r17 and r18 as the original holds them at its season_list call: the clubs' cell, then the last list; the club's record
    // offset (the caller's r18 without a club), then the stage byte once a list was found. A season_list of another year can
    // reach a file import (the season object's creation or re-target), whose inputs include r13-r31.
    std::uint32_t held17 = c.toc(toc::clubs), held18 = club != none ? club * club_record_size : c.r(18);
    for (;;) {
        // The date rolls into the next year past day 365.
        while ((day & 0xffff) >= 0x16e) {
            day = 0;
            ++year;
        }
        const auto year16 = year & 0xffff, day16 = day & 0xffff;
        if (year16 > (end_year & 0xffff) || (year16 == (end_year & 0xffff) && day16 > (end_day & 0xffff))) return count;
        for (; (slot & 0xff) < 3; ++slot) {
            for (std::uint32_t at = 0; sext8(at) < std::int32_t(kind_count); ++at) {
                const auto kind = c.u8(kinds + std::uint32_t(sext8(at)));
                if (sext8(kind) == -1) continue;
                c.set({{13, buffer(c)}, {14, pool(c)}, {17, held17}, {18, held18}, {19, at}, {20, count}, {21, slot}, {22, year},
                       {23, day}, {24, kind_count}, {25, kinds}});
                c.link(0x1048b360);
                const auto list = season_list(c, object, year, day, slot, kind);
                held17 = list;
                if (list == 0) continue;
                held18 = std::uint32_t(sext8(stage));
                rewind(c, list);
                while (const auto item = next_item(c, list, 0x1048b480)) {
                    if (sext8(stage) != -2 && sext8(stage) != sext8(c.u8(item + field::stage))) continue;
                    if (club != none) {
                        const auto home = c.u32(item + fixture::home_id);
                        if (club != home && club != c.u32(item + fixture::away_id)) continue;
                        if (sext8(side) != -1 &&
                            sext8(c.u8(item + (club == home ? field::home_side : field::away_side))) != sext8(side))
                            continue;
                    }
                    if (competition != none && competition != c.u32(item + fixture::competition_id)) continue;
                    if (target != 0 && !append_copy(c, target, item, 0x1048b410)) {
                        assertion(c, frame, 0x1048b42c, 0x48, 0x38, 0x93a,
                                  {{13, buffer(c)}, {14, pool(c)}, {15, end_year}, {16, end_day}, {17, list},
                                   {18, std::uint32_t(sext8(stage))}, {19, at}, {20, count}, {21, slot}, {22, year}, {23, day},
                                   {24, kind_count}, {25, kinds}, {26, object}, {27, club}, {28, target}, {29, competition},
                                   {30, stage}, {31, side}});
                        return count;
                    }
                    ++count;
                }
            }
        }
        slot = 0;
        ++day;
    }
}

// 0x1048b4e0: from a date (year, day, slot cells) backward (direction 0) or forward, the fixtures of the competition or, without
// one, of the up to two clubs given (the kinds of the clubs' leagues, their national team descriptors' bytes and the kinds the
// descriptor rows linked to their competitions add), through a round window, the clubs, the side byte and two score modes;
// matches are appended to `filters.target`. `filters.limit` says when to stop: n > 0 after the n-th match, -1 after the first
// (and past 2 years' distance, else 5), -2 at the end of the first slot that has any. The cells take the date where it stopped;
// the result is how many matches were found.
std::uint32_t club_neighbour_fixture(Cpu& c, std::uint32_t object, std::uint32_t year_cell, std::uint32_t day_cell,
                                     std::uint32_t slot_cell, std::uint32_t direction, std::uint32_t competition,
                                     std::uint32_t round_from, std::uint32_t round_to, const NeighbourFilters& filters) {
    Frame frame(c, 0x1048b4e0, 0xf0, {.first_gpr = 13});
    const auto kinds = frame.at(0x48);
    const auto club_a = filters.club_a, club_b = filters.club_b;
    const auto limit = std::int32_t(filters.limit);
    std::int32_t year = sext16(c.u16(year_cell));
    std::int32_t day = sext16(c.u16(day_cell));
    std::uint32_t slot = c.u8(slot_cell);
    std::uint32_t count = 0;
    std::uint32_t kind_count = 0;  // as r27: the kinds are written at its signed byte
    for (unsigned n = 0; n < 12; ++n) c.put8(kinds + n, 0xff);
    const auto add_kind = [&](std::uint32_t kind) { c.put8(kinds + std::uint32_t(sext8(kind_count++)), kind); };
    // The national team descriptor rows that carry the club's competition link add their byte to the kinds.
    const auto add_team_rows = [&](std::uint32_t record) {
        const auto table = c.toc(national_team::rows);
        for (unsigned n = 0; sext8(n) < 34; ++n) {
            const auto row = table + n * national_team::row_size;
            const auto link = c.u32(record + query::club_competition_link);
            if (c.u32(row + query::row_first) == 0 && link != 0 && c.u32(row + query::row_second) == c.u32(link + query::link_key))
                add_kind(c.u8(row + national_team::row_byte));
        }
    };
    if (competition != none) {
        c.put8(kinds, kind_of_record(c, record_of(c, competition), 0x1048b5c0));
        kind_count = 1;
    } else {
        if (club_a != none) {
            const auto record = club_record(c, club_a);
            if (sext8(club_call(c, query::routine::club_is_national, record, 0x1048b5e8)) != 0) {
                c.put8(kinds, 0);
                c.put8(kinds + 1, 1);
                kind_count = 2;
            } else {
                c.put8(kinds, club_call(c, query::routine::club_kind, record, 0x1048b610));
                c.link(0x1048b61c);
                c.put8(kinds + 1, national_team_byte(c, record));
                kind_count = 2;
                add_team_rows(record);
            }
        }
        if (club_b != none) {
            const auto record = club_record(c, club_b);
            add_kind(club_call(c, query::routine::club_kind, record, 0x1048b6a4));
            c.link(0x1048b6bc);
            add_kind(national_team_byte(c, record));
            add_team_rows(record);
        }
    }
    // A kind that an earlier one repeats is dropped from the later place.
    const auto total = sext8(kind_count);
    for (std::int32_t i = 0; i < total - 1; ++i)
        for (std::int32_t j = sext8(i + 1); sext8(j) < total; ++j)
            if (sext8(c.u8(kinds + i)) > -1 && sext8(c.u8(kinds + i)) == sext8(c.u8(kinds + std::uint32_t(sext8(j)))))
                c.put8(kinds + std::uint32_t(sext8(j)), 0xff);

    const bool forward = sext8(direction) != 0;
    // Where the search stops: the cells take the date (as 16-bit halfwords) and the slot byte.
    const auto stop = [&](std::uint32_t day_value, std::uint32_t year_value, std::uint32_t slot_value) {
        c.put16(day_cell, day_value);
        c.put16(year_cell, year_value);
        c.put8(slot_cell, slot_value);
        return count;
    };
    // Whether a fixture of a visited list passes every filter.
    const auto accepted = [&](std::uint32_t item, std::int32_t stage, std::int32_t side) {
        if (stage != -2 && stage != sext8(c.u8(item + field::stage))) return false;
        if (competition != none && competition != c.u32(item + fixture::competition_id)) return false;
        if (!round_in(c, item, round_from, round_to)) return false;
        if (!club_plays(c, item, club_a) || !club_plays(c, item, club_b)) return false;
        if (side != -1 && (sext8(c.u8(item + field::home_side)) != side || sext8(c.u8(item + field::away_side)) != side))
            return false;
        const auto score = sext8(c.u8(item + field::score));
        if (sext8(filters.mode_a) == 0 && score != -1) return false;
        if (sext8(filters.mode_a) == 1 && score == -1) return false;
        if (sext8(filters.mode_b) == 0 && score < -1) return false;
        return true;
    };
    for (;;) {
        for (; forward ? sext16(day) < 0x16e : sext16(day) >= 0; day += forward ? 1 : -1) {
            for (; forward ? sext16(slot) < 3 : sext16(slot) >= 0; slot += forward ? 1 : -1) {
                for (std::int32_t at = 0; at < total; ++at) {
                    const auto kind = c.u8(kinds + std::uint32_t(at));
                    if (sext8(kind) == -1) continue;
                    const auto year16 = std::uint32_t(sext16(year)) & 0xffff, day16 = std::uint32_t(day) & 0xffff;
                    c.link(forward ? 0x1048b7e8 : 0x1048bb60);
                    const auto list = season_list(c, object, year16, day16, slot & 0xff, kind);
                    if (list == 0) continue;
                    rewind(c, list);
                    // The caller's parameter area is read again as each list starts.
                    const auto stage = sext8(filters.stage), side = sext8(filters.side);
                    while (const auto item = next_item(c, list, forward ? 0x1048ba1c : 0x1048bd94)) {
                        if (!accepted(item, stage, side)) continue;
                        if (!append_copy(c, filters.target, item, forward ? 0x1048b95c : 0x1048bcd4)) {
                            const auto position = kinds + std::uint32_t(at);
                            if (forward)
                                neighbour_copy_failure(c, frame, true,
                                          {{13, day16}, {14, position}, {15, competition}, {16, round_from}, {17, round_to},
                                           {18, club_a}, {19, club_b}, {20, std::uint32_t(limit)}, {21, filters.mode_a},
                                           {22, filters.mode_b}, {23, count}, {24, slot}, {25, std::uint32_t(day)},
                                           {26, std::uint32_t(side)}, {27, std::uint32_t(stage)}, {28, std::uint32_t(total)},
                                           {29, std::uint32_t(at)}, {30, list}, {31, year16}});
                            else
                                neighbour_copy_failure(c, frame, false,
                                          {{13, day16}, {14, year16}, {15, competition}, {16, round_from}, {17, round_to},
                                           {18, club_a}, {19, club_b}, {20, std::uint32_t(limit)}, {21, filters.mode_a},
                                           {22, filters.mode_b}, {23, count}, {24, slot}, {25, std::uint32_t(day)}, {26, list},
                                           {27, std::uint32_t(at)}, {28, std::uint32_t(total)}, {29, std::uint32_t(stage)},
                                           {30, std::uint32_t(side)}, {31, position}});
                            return count;
                        }
                        ++count;
                        if (limit == -1 || std::int32_t(count & 0xffff) == limit) return stop(day16, year16, slot);
                    }
                }
            }
            slot = forward ? 0 : 2;
            if (limit == -2 && (count & 0xffff) != 0) return stop(std::uint32_t(day), std::uint32_t(sext16(year)), slot);
        }
        // The next (or previous) year: the search gives up 5 years away, or 2 when it wants only the nearest match (limit -1).
        year += forward ? 1 : -1;
        year = sext16(year);
        const auto first = std::int32_t(c.u16(year_cell));
        const auto apart = forward ? sext16(year) - sext16(first) : sext16(first) - sext16(year);
        day = forward ? 0 : 0x16d;
        if (apart >= 5 || (limit == -1 && apart > 1)) return stop(std::uint32_t(day), std::uint32_t(sext16(year)), slot);
    }
}
}

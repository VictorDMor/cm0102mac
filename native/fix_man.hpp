#pragma once
// FIX_MAN.CPP, the fixture manager (tools/fix_man_audit.py). A season object (0x1184 bytes, fix_man_detail.hpp) keeps the
// fixtures of one year by day (366), slot (3) and competition kind, one game list each; the objects form a chain, each
// season spilled to fixtures_<year>.tmp in CM3_TEMP when the chain moves to another year. The first object of the chain
// also keeps the clubs' last fixture dates (club_dates.tmp) and the global list of fixture legs (check_fixture_legs.tmp).
// Written native-first (CLAUDE.md, 2026-11-06): native locals inside, the guest ABI at the edge (fix_man_adapter.cpp);
// frames only where a call or an assertion needs the original stack, or a reader of the stack contract
// (tools/stack_contract.py module FIX_MAN.CPP) reads what a routine leaves.
#include "guest_abi.hpp"
#include <cstdint>
#include <initializer_list>
#include <type_traits>

namespace cm::aot {
// fix_man_adapter.hpp: whether FIX_MAN's C++ runs `entry` in this process now (no checker, probe or CM_FIX_MAN_ORIGINAL).
bool fix_man_owns(std::uint32_t entry);
}

namespace cm::aot::fix_man {
// Block 1a (fix_man_store.cpp): the store's core. Arguments are the registers' words where the original uses them whole
// (the year, day, slot and kind of season_list are masked as the original masks them, and passed on unmasked).

// The fixture list of competition kind `kind`, slot `slot` of day `day` in year `year`, from the season object `object`
// or, walking the chain (creating or re-targeting the next object), the object of that year. 0 when no object can be made
// (after the assertion). 0x1048a430; its frame image is read later (stack contract), so it is kept on every path.
std::uint32_t season_list(guest::Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t day, std::uint32_t slot,
                          std::uint32_t kind);
// The same list for a date record (halfword day at +0, year at +2) in the manager's first object. 0x1048d420.
std::uint32_t list_at_date(guest::Cpu& c, std::uint32_t date, std::uint32_t slot, std::uint32_t kind);
// Removes a fixture from its list in the season object of its year; whether the list held it. 0x1048a140.
bool remove_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t match);
// Appends a copy of the fixture to its list in the season object of its year (assertion 0x3eb when the list cannot grow).
// 0x10489600; its prologue image is read later (stack contract).
void add_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t match);
// The stored fixture equal (0x50 bytes) to the argument, 0 for none or a null argument. 0x1048ad10.
std::uint32_t find_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t match);
// The fixture's slot in its day: 1 for weekday 5 or 6 (only 6 for the nations of weekend_nation), else 2. 0x1048e760.
std::uint32_t day_kind(guest::Cpu& c, std::uint32_t competition, std::int16_t weekday);
// The byte of the national team descriptor row of the nation a national competition does not belong to; -1 for none.
// 0x1048eab0.
std::uint32_t national_team_byte(guest::Cpu& c, std::uint32_t competition);
// A club's last fixture year class from the date array: 2001, or 2002 when the entry's top bit is set. The argument is the
// address of the word holding the club's index. 0x1048e250.
std::uint32_t club_last_fixture_class(guest::Cpu& c, std::uint32_t club_index_address);
// A club's last fixture year (the entry's low 15 bits), today's year when the entry is empty. 0x1048e280.
std::uint32_t club_last_fixture_year(guest::Cpu& c, std::uint32_t club_index_address);
// Notes a fixture's year in both clubs' date entries (assertion 0x1031 without the array). 0x1048e590.
void note_fixture_year(guest::Cpu& c, std::uint32_t match);
// Block 3a (fix_man_clashes.cpp): the clash checks of a new fixture.
// The clashes of a new fixture: builds the competition kinds to look at from its clubs' competitions and scans the day and its
// neighbours for each; a new list of the clashing fixtures with the worst code left in the word `code_address` (and 0x15 when
// nothing clashes and no national fixture explains it), or 0 (and 0 in the word) without clashes or after an assertion.
// `flag` (a signed byte) asks for the extra pass. 0x1048bea0.
std::uint32_t fixture_clashes(guest::Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t code_address, std::uint32_t flag);
// One scan of the fixtures of the day `match`'s date moved by `offset` days (a signed byte), in the lists of the kinds in `kinds`
// (`kind_count` bytes, -1 for none): appends each clashing fixture to `found` and raises the code word. Its prologue image and
// the stale bytes it reads are part of the stack contract (see the .cpp). 0x1048c360.
void scan_clashes(guest::Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t code_address, std::uint32_t found,
                  std::uint32_t kinds, std::uint32_t kind_count, std::uint32_t date, std::uint32_t offset);
// Block 2 (fix_man_lifecycle.cpp): the season objects' lifecycle and files.
// The constructor of a season object for `year` (0x1184 bytes at `object`): the CD check for a primary object without a
// previous one, the chain link, the clubs' date array and the legs for the primary, the arrays and empty lists, then the
// year's file. Returns `object` (also after an assertion). 0x10487ff0.
std::uint32_t season_construct(guest::Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t previous, std::uint32_t primary);
// The destructor: saves the year, frees the lists and arrays (for the primary the next objects and the date array) and the
// object when `flags` (a halfword) is above 0. Returns `object`. 0x104883b0.
std::uint32_t season_destroy(guest::Cpu& c, std::uint32_t object, std::uint32_t flags);
// Moves the object to another year: saves the current one, moves a next object out of the way, rebuilds the lists and
// loads the year's file. Whether it succeeded (false after an assertion). 0x10488590.
bool season_retarget(guest::Cpu& c, std::uint32_t object, std::uint32_t year);
// Writes fixtures_<year>.tmp (count, every fixture, the count again at offset 0; removes the file when empty); with `recurse`
// (a byte) for the primary also the next objects, the dates and the legs. Whether it succeeded. 0x1048a580.
bool season_save(guest::Cpu& c, std::uint32_t object, std::uint32_t recurse);
// Reads fixtures_<year>.tmp (years from 0x7bc) and appends each fixture, its clubs, competition and row resolved, to its list. 0x1048a930.
void season_load(guest::Cpu& c, std::uint32_t object);
// Allocates the clubs' date array (a halfword per club) and reads club_dates.tmp into it, or zeroes it. 0x1048e2b0.
void club_dates_allocate(guest::Cpu& c);
// Writes club_dates.tmp from the clubs' date array. 0x1048e460.
void club_dates_save(guest::Cpu& c);
// Empties the global list of fixture legs and reads check_fixture_legs.tmp into it. 0x1048e8a0.
void legs_load(guest::Cpu& c);
// Writes check_fixture_legs.tmp from the list of fixture legs (nothing when it is empty). 0x1048e9b0.
void legs_save(guest::Cpu& c);
// Block 1b (fix_man_queries.cpp): the fixture queries. Filter words are -1 for "any" (the round window: `to` -1 means exactly `from`).
// The fixtures of (year, day, slot) in the lists of the competition's kind with this competition id, round halfword and stage byte
// (-2 any), copied to the target list; how many (assertion 0x633 when the list cannot grow). 0x1048a2a0.
std::uint32_t copy_day_fixtures(guest::Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t day, std::uint32_t slot,
                                std::uint32_t competition, std::uint32_t round, std::uint32_t stage, std::uint32_t target);
// The first fixture of the competition, round and clubs from the date the cells hold, backward (direction 0) or forward, giving up 5
// years away; the cells (year, day halfwords, slot byte) take its date. `club_b` is the caller's word at sp+0x38. 0x1048aea0.
std::uint32_t find_fixture_near(guest::Cpu& c, std::uint32_t object, std::uint32_t year_cell, std::uint32_t day_cell,
                                std::uint32_t slot_cell, std::uint32_t direction, std::uint32_t competition, std::uint32_t round,
                                std::uint32_t club_a, std::uint32_t club_b);
// Whether the date record (day, year halfwords) holds a fixture of the competition in any slot of the manager's first object
// (assertion 0xe88 for a null date). 0x1048d460.
bool date_has_competition(guest::Cpu& c, std::uint32_t date, std::uint32_t competition);
// Whether the day holds a fixture with this stadium word (+0x18) in the kinds 0..7 and the stadium's own, in slot `slot` or (-1, a
// signed byte) all three. 0x1048d650.
bool date_has_stadium_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t stadium, std::uint32_t day, std::uint32_t year,
                              std::uint32_t slot);
// The fixtures from (day, year) to (end_day, end_year) in the kinds of a club or competition, filtered by the stage byte (-2
// any), the club and its side byte, and the competition, copied to `target` (0: only counted); how many (assertion 0x93a).
// `stage` and `side` are the bytes of the caller's parameter area at sp+0x3b and sp+0x3f. Its prologue image is read later
// (stack contract). 0x1048b180.
std::uint32_t copy_range_fixtures(guest::Cpu& c, std::uint32_t object, std::uint32_t day, std::uint32_t year, std::uint32_t end_day,
                                  std::uint32_t end_year, std::uint32_t club, std::uint32_t target, std::uint32_t competition,
                                  std::uint32_t stage, std::uint32_t side);
// The caller's stack arguments of club_neighbour_fixture: words at sp+0x38 and sp+0x3c, the halfword at sp+0x4e, the word at
// sp+0x50 and the bytes at sp+0x57, 0x5b, 0x5f and 0x63.
struct NeighbourFilters {
    std::uint32_t club_a, club_b;  // the clubs of the fixture (-1 for any)
    std::int16_t limit;            // when to stop: n > 0 after the n-th match, -1 after the first (giving up 2 years away, else 5), -2 at the end of the first slot with any
    std::uint32_t target;          // the list the matches are copied to
    std::uint8_t mode_a;           // 0: only fixtures without a result; 1: only with one
    std::uint8_t stage;            // stage byte filter (-2 any)
    std::uint8_t side;             // side byte filter (-1 any)
    std::uint8_t mode_b;           // 0: no fixture with a score byte below -1
};
// The filters as the caller's parameter area at `sp` holds them.
inline NeighbourFilters neighbour_filters(guest::Cpu& c, std::uint32_t sp) {
    return {c.u32(sp + 0x38), c.u32(sp + 0x3c), c.i16(sp + 0x4e), c.u32(sp + 0x50),
            c.u8(sp + 0x57),  c.u8(sp + 0x5b),  c.u8(sp + 0x5f),  c.u8(sp + 0x63)};
}
// The fixtures from the date the cells hold, backward (direction 0) or forward, of the competition or of the up to two clubs'
// kinds, through the round window, clubs, side byte and modes, copied to `filters.target` until `filters.limit` says stop; the
// cells take the date where it stopped; how many it copied (assertions 0xa53, 0xaf4). 0x1048b4e0.
std::uint32_t club_neighbour_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t year_cell, std::uint32_t day_cell,
                                     std::uint32_t slot_cell, std::uint32_t direction, std::uint32_t competition,
                                     std::uint32_t round_from, std::uint32_t round_to, const NeighbourFilters& filters);

// Block 3c (fix_man_daily.cpp): the day's pass and the rescheduling of clashes.
// The day change's pass over the object: the friendly checks of weekdays 2 and 3, the queued clash news told to the clubs, on a
// weekend day that opens a new week the friendlies no human club plays removed, the fixture legs replayed into the cups and
// cleared. 0x10489280.
void daily_pass(guest::Cpu& c, std::uint32_t object);
// Re-adds a club's fixtures of the days around a date (club: a record whose first word is its id; date: a date record): each
// one removed, re-planned and added again. 0x1048a020.
void readd_club_fixtures(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t date);
// Resolves a clash code 0x14 for the fixture `mover` (the first of the clash list `clashes`'s items is the other one): the
// weaker's date is set to the next free one by weekday and re-added; false when the moved fixture was a friendly (byte +0x3a 1)
// with clashes of its own, true otherwise (assertion 0xde5 for a null fixture or an empty list). 0x1048ce90.
bool resolve_clash(guest::Cpu& c, std::uint32_t object, std::uint32_t mover, std::uint32_t clashes);
// After a fixture was added (nothing for a friendly's competition): for each side's club whose nation plays, the first fixture
// of the club two days before (and two days after) the added fixture's date that is not a friendly moves a day further out, unless
// the clash search at its new date lists a fixture other than the moved one. Its prologue image is read later (stack contract). 0x1048d8b0.
void settle_after_add(guest::Cpu& c, std::uint32_t object, std::uint32_t added);
// Block 3b (fix_man_schedule.cpp): adding a fixture on a day and moving it to a free date.
// Adds a fixture (a copy) to the season of its year, first noting the clubs' dates and, for a date not after today, planning a
// new one (replan_fixture); moves a fixture planned on a weekend day to the club's preferred weekday; for clashes (the checks of
// block 3a, at most ten nested adds: the depth word in the TOC) either hands them to the competition's policy (code 0x14),
// asks the competition's callback, plans another date or adds the fixture and moves the fixtures it clashed with, noting each
// move as a news item. `first` (a signed byte, nonzero) resets the depth. Whether the fixture was added (0 after a refused
// clash or an assertion). 0x104888f0; its prologue image is read later (stack contract).
bool schedule_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t match, bool first);
// A clash news item: finds the pending item of the same clubs, competition and sides in the season object's list and updates
// its date, or appends a new one for `match` and the fixture it was moved for (`other`; with `other` 0 the date record `date`).
// 0x10488ff0.
void note_clash(guest::Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t other, std::uint32_t date);
// For a fixture of a national team's competition, notes in the injuries object the day before the fixture as the date each of
// its clubs (other than the competition's own nation) must be released. 0x104897a0.
void note_national_absences(guest::Cpu& c, std::uint32_t match);
// Plans a free date for a fixture (null: an assertion): the earliest and last date by the fixture's kind (byte +0x3a: a jump
// table of 11 cases), then the first date at the weekdays of the ten-halfword table after today at which the clash checks
// accept it; else the later of its date and today, two days on. 0x10489900; its stack contract: it leaves 4 bytes through its
// first DATE call and reads add_fixture's leftovers at sp+256 and a DATE call's at sp+120.
void replan_fixture(guest::Cpu& c, std::uint32_t object, std::uint32_t match);

// A `bl entry` from another module's C++, whose next instruction is `back`, with r3..r10 and the stack words already as the
// original passes them. While FIX_MAN's C++ runs the entry in this process (fix_man_owns), `typed` calls its typed function
// directly in the caller's frame, as the dispatcher's hook would (r3 takes a result as the hook sets it); otherwise (a checker
// that answers or checks the call, a probe, CM_FIX_MAN_ORIGINAL) the call goes through the dispatcher. Returns r3.
template <class Typed> std::uint32_t call(guest::Cpu& c, std::uint32_t entry, std::uint32_t back, Typed&& typed) {
    if (!fix_man_owns(entry)) {
        c.call(entry, back);
        return c.r(3);
    }
    c.link(back);
    c.s.pc = entry;
    using Result = std::invoke_result_t<Typed&>;
    if constexpr (std::is_void_v<Result>) typed();
    else if constexpr (std::is_same_v<Result, bool>) c.set(3, typed() ? 1u : 0u);
    else c.set(3, std::uint32_t(typed()));
    c.finish();
    return c.r(3);
}
// The same with the arguments put in r3 onwards first (`invoke`'s convention).
template <class Typed>
std::uint32_t call(guest::Cpu& c, std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments, Typed&& typed) {
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    return call(c, entry, back, typed);
}
// `bl 0x1048b180` (copy_range_fixtures) and `bl 0x1048b4e0` (club_neighbour_fixture) with r3..r10 and the caller's parameter
// area already as the original sets them, read as the dispatcher's hook reads them.
inline std::uint32_t call_copy_range_fixtures(guest::Cpu& c, std::uint32_t back) {
    return call(c, 0x1048b180, back, [&c] {
        return copy_range_fixtures(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u8(c.sp() + 0x3b),
                                   c.u8(c.sp() + 0x3f));
    });
}
inline std::uint32_t call_club_neighbour_fixture(guest::Cpu& c, std::uint32_t back) {
    return call(c, 0x1048b4e0, back, [&c] {
        return club_neighbour_fixture(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), neighbour_filters(c, c.sp()));
    });
}
}

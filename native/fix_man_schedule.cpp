// FIX_MAN.CPP block 3b: adding a fixture and moving it (tools/fix_man_audit.py). schedule_fixture is the module's entry for a
// new or changed fixture: it plans a date, checks the clashes, and either adds the fixture (moving the ones it clashed with and
// noting each as a news item) or plans another date. Native-first; frames only where a call, an assertion, a buffer a callee
// writes or the stack contract (fix_man.hpp) needs the original's.
//
// The other FIX_MAN blocks' routines are called directly (fix_man.hpp), with the argument registers the original sets
// before its `bl` still set.
#include "date.hpp"
#include "fix_man.hpp"
#include "fix_man_detail.hpp"
#include <array>

namespace cm::aot::fix_man {
namespace {
using date::Date;
using guest::Cpu;
using guest::Frame;
using namespace detail;
namespace sch = schedule;

// A date's day and year, what every comparison here looks at. The original compares the year as an unsigned halfword first,
// then the day as a signed one.
struct When {
    std::int16_t day;
    std::uint16_t year;
};
When when(const Date& d) { return {d.day(), d.year()}; }
bool later(When a, When b) { return a.year != b.year ? a.year > b.year : a.day > b.day; }
// A date record the original copies as two words (its 5 bytes and 3 more of the frame). The reads touch all 8 bytes, as the
// original's do (stack contract: the 3 bytes are stale and reach nowhere else).
When whole(Cpu& c, std::uint32_t at) {
    const auto first = c.u32(at);
    [[maybe_unused]] const auto rest = c.u32(at + 4);
    return {std::int16_t(first >> 16), std::uint16_t(first)};
}
// What the original copies field by field.
void assign(const Date& to, const Date& from) {
    to.set_day(std::uint16_t(from.day()));
    to.set_year(from.year());
    to.set_leap(from.leap());
}
std::uint32_t extend(std::int32_t value) { return std::uint32_t(value); }

// A DATE.CPP call: arguments, then the call with the address after the original's bl.
void call_date(Cpu& c, std::uint32_t entry, std::uint32_t back, std::initializer_list<std::pair<unsigned, std::uint32_t>> args) {
    c.set(args);
    c.call(entry, back);
}
// The date a day and year make, in the buffer `out`.
void make_date(Cpu& c, std::uint32_t out, std::uint32_t day_word, std::uint32_t year, std::uint32_t back) {
    call_date(c, sch::routine::make_date, back, {{3, out}, {4, extend(std::int16_t(day_word))}, {5, year}});
}
// A fixture's own date, in the buffer `out`.
void fixture_date(Cpu& c, std::uint32_t match, std::uint32_t out, std::uint32_t back) {
    make_date(c, out, c.u16(match + fixture::day), c.u16(match + fixture::year), back);
}
void destroy_list(Cpu& c, std::uint32_t list, std::uint32_t back) {
    c.set({{3, list}, {4, 1}});
    c.call(list::destroy, back);
}
void destroy_if(Cpu& c, std::uint32_t list, std::uint32_t back) {
    if (list != 0) destroy_list(c, list, back);
}

// The clash checks (block 3a, 0x1048bea0): the list of clashing fixtures (0 for none) and the code the call leaves in the
// frame word at 0x38 (a signed word).
struct Clashes {
    std::uint32_t list;
    std::int32_t code;
};
Clashes check_clashes(Cpu& c, const Frame& frame, std::uint32_t object, std::uint32_t match, bool extra_pass, std::uint32_t back) {
    c.set({{3, object}, {4, match}, {5, frame.at(0x38)}, {6, extra_pass ? 1u : 0u}});
    c.link(back);
    c.set(3, fixture_clashes(c, object, match, frame.at(0x38), extra_pass ? 1u : 0u));
    return {c.r(3), c.i32(frame.at(0x38))};
}
bool answer(Cpu& c) { return std::int8_t(c.r(3)) != 0; }
std::uint32_t cell_object(Cpu& c, std::int32_t cell) { return c.u32(c.toc(cell)); }

// A fixture's day-kind byte for the weekday `weekday_word` (block 1a's query), after the call it follows.
void set_slot(Cpu& c, std::uint32_t match, std::uint32_t weekday_word, std::uint32_t back) {
    c.link(back);
    c.put8(match + fixture::day_slot, day_kind(c, c.u32(match + fixture::record), std::int16_t(weekday_word)));
}
}

// A clash news item (0xe4 bytes, built in this frame). The item of the same clubs, competition and sides is updated in place.
void note_clash(Cpu& c, std::uint32_t object, std::uint32_t match, std::uint32_t other, std::uint32_t date) {
    Frame frame(c, 0x10488ff0, 0x140, {.first_gpr = 27});
    const auto item = frame.at(0x38);
    // The original's registers: callees save r30 and r31 below their frame, and the list append copies those bytes into the item.
    c.set({{27, object}, {28, match}, {29, other}, {30, date}});
    if (c.u32(object + season::pending) == 0) {
        c.set(3, list::size);
        c.call(routine::allocate, 0x10489024);
        const auto created = c.r(3);
        c.set(31, created);
        if (created != 0) c.call(list::construct, 0x10489030);
        c.put32(object + season::pending, created);
    }
    const auto first = c.u32(object + season::pending);
    c.put32(first + list::cursor, c.u32(first + list::head));
    const auto same_field = [&](std::uint32_t existing, unsigned index, std::uint32_t expected, std::uint32_t at) {
        c.set({{3, existing}, {4, index}});
        c.call(sch::routine::news_get, at + 4);
        return c.r(3) == expected;
    };
    const auto set_field = [&](std::uint32_t target, unsigned index, std::uint32_t value, std::uint32_t at) {
        c.set({{3, target}, {4, index}, {5, value}});
        c.call(sch::routine::news_set, at + 4);
    };
    for (;;) {
        c.set(3, c.u32(object + season::pending));
        c.call(list::next, 0x104890f4);
        const auto existing = c.r(3);
        c.set(31, existing);
        if (existing == 0) break;
        if (same_field(existing, sch::news::home, c.u32(match + fixture::home_id), 0x10489050) &&
            same_field(existing, sch::news::away, c.u32(match + fixture::away_id), 0x10489068) &&
            same_field(existing, sch::news::competition, c.u32(match + fixture::competition_id), 0x10489080) &&
            same_field(existing, sch::news::side_home, extend(c.i8(match + sch::field::side_home)), 0x10489098) &&
            same_field(existing, sch::news::side_away, extend(c.i8(match + sch::field::side_away)), 0x104890b4)) {
            // The same news: only its date moves.
            set_field(existing, sch::news::day, c.u16(match + fixture::day), 0x104890d4);
            set_field(existing, sch::news::year, c.u16(match + fixture::year), 0x104890e4);
            return;
        }
    }
    c.set({{3, item}, {4, sch::news::kind}, {5, 0}});
    c.call(sch::routine::news_make, 0x1048910c);
    set_field(item, sch::news::home, c.u32(match + fixture::home_id), 0x10489118);
    set_field(item, sch::news::away, c.u32(match + fixture::away_id), 0x10489128);
    set_field(item, sch::news::competition, c.u32(match + fixture::competition_id), 0x10489138);
    set_field(item, sch::news::half_32, extend(c.i16(match + sch::field::half_32)), 0x10489148);
    set_field(item, sch::news::half_30, extend(c.i16(match + sch::field::half_30)), 0x10489158);
    set_field(item, sch::news::day, c.u16(match + fixture::day), 0x10489168);
    set_field(item, sch::news::year, c.u16(match + fixture::year), 0x10489178);
    set_field(item, sch::news::side_home, extend(c.i8(match + sch::field::side_home)), 0x1048918c);
    set_field(item, sch::news::side_away, extend(c.i8(match + sch::field::side_away)), 0x104891a0);
    if (other != 0) {
        set_field(item, sch::news::other_home, c.u32(other + fixture::home_id), 0x104891b8);
        set_field(item, sch::news::other_away, c.u32(other + fixture::away_id), 0x104891c8);
        set_field(item, sch::news::other_competition, c.u32(other + fixture::competition_id), 0x104891d8);
        set_field(item, sch::news::other_half_32, extend(c.i16(other + sch::field::half_32)), 0x104891e8);
        set_field(item, sch::news::other_half_30, extend(c.i16(other + sch::field::half_30)), 0x104891f8);
        set_field(item, sch::news::other_day, c.u16(other + fixture::day), 0x10489208);
        set_field(item, sch::news::other_year, c.u16(other + fixture::year), 0x10489218);
    } else {
        set_field(item, sch::news::other_home, 0xffffffff, 0x1048922c);
        set_field(item, sch::news::other_day, extend(c.i16(date)), 0x1048923c);
        set_field(item, sch::news::other_year, c.u16(date + 2), 0x1048924c);
    }
    c.set({{3, c.u32(object + season::pending)}, {4, item}, {5, sch::news::size}});
    c.call(list::append, 0x10489260);
}

void note_national_absences(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x104897a0, 0x60, {.first_gpr = 30});
    const auto stage = [&] { return c.u32(c.u32(match + sch::field::stage_group) + sch::stage::link); };
    const auto nation = [&] { return c.u32(stage() + sch::stage::nation); };
    const auto group = c.u32(match + sch::field::stage_group);
    if (group == 0 || c.u32(group + sch::stage::link) == 0 || nation() == 0) return;
    if (c.u8(nation() + sch::stage::nation_kind) != sch::stage::national) return;
    // The day before the fixture, for the home club and then the away club, unless the club is of the competition's own nation.
    const auto note = [&](std::uint32_t id, std::uint32_t date_at, std::uint32_t shifted, std::uint32_t back_make,
                          std::uint32_t back_shift, std::uint32_t back_note) {
        make_date(c, date_at, c.u16(match + fixture::day), c.u16(match + fixture::year), back_make);
        call_date(c, sch::routine::subtract_days, back_shift, {{3, shifted}, {4, date_at}, {5, 1}});
        assign(Date(c, date_at), Date(c, shifted));
        c.set({{3, cell_object(c, sch::cell::injuries)}, {4, date_at}, {5, 3}, {6, id}, {7, nation()}});
        c.call(sch::routine::note_absence, back_note);
    };
    if (const auto home = c.u32(match + fixture::home); home != 0 && c.u32(home + sch::club::nation) != nation())
        note(c.u32(match + fixture::home_id), frame.at(0x50), frame.at(0x40), 0x10489818, 0x10489828, 0x10489860);
    if (const auto away = c.u32(match + fixture::away); away != 0 && c.u32(away + sch::club::nation) != nation())
        note(c.u32(match + fixture::away_id), frame.at(0x48), frame.at(0x38), 0x10489898, 0x104898a8, 0x104898e0);
}

void replan_fixture(Cpu& c, std::uint32_t object, std::uint32_t match) {
    // Its first DATE call (0x10489950's return) leaves 4 bytes the import bridge reads; the stale words read at sp+256 (0xfc) and
    // sp+120 (0x74) are the ones the stack contract names.
    Frame frame(c, 0x10489900, 0x1a0, {.first_gpr = 22});
    constexpr std::uint32_t earliest_at = 0x104, until_at = 0xfc, planned_at = 0xf4, candidate_at = 0xec, cursor_at = 0xe4;
    const Date earliest(c, frame.at(earliest_at)), until(c, frame.at(until_at)), planned(c, frame.at(planned_at)),
        candidate(c, frame.at(candidate_at)), cursor(c, frame.at(cursor_at));
    std::uint32_t back = 0x10489930;
    for (const auto at : {earliest_at, until_at, planned_at, candidate_at, cursor_at}) {
        call_date(c, sch::routine::default_date, back, {{3, frame.at(at)}});
        back += 8;
    }
    // The weekdays to try, as a 3 by 3 table (-1 for none), copied into the frame (18 bytes at 0x15c). The copy is a leftover a
    // later copy of a frame buffer can read (the clash news item's padding, in schedule_fixture's frames), so it is kept.
    const auto table = c.toc(toc::halfword_table);
    constexpr std::uint32_t table_at = 0x15c;
    for (unsigned n = 0; n < 4; ++n) c.put32(frame.at(table_at + n * 4), c.u32(table + n * 4));
    c.put16(frame.at(table_at + 0x10), c.u16(table + 0x10));
    std::array<std::int16_t, 9> weekdays;
    for (unsigned n = 0; n < 9; ++n) weekdays[n] = c.i16(frame.at(table_at + n * 2));
    if (match == 0) {
        assertion(c, frame, 0x10489998, 0x13c, 0xdc, 0x4d7,
                  {{22, object}, {23, match}, {28, c.toc(toc::today)}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
        return;
    }
    fixture_date(c, match, frame.at(0xcc), 0x104899ec);
    assign(planned, Date(c, frame.at(0xcc)));
    // A match between national teams or a cup tie of a kind 3 or 4 competition is recorded in the global list of legs.
    c.set(3, extend(c.i16(match + sch::field::half_30)));
    c.call(sch::routine::last_digit, 0x10489a0c);
    auto digit = std::int8_t(c.r(3));
    if (digit != 3) {
        c.set(3, extend(c.i16(match + sch::field::half_30)));
        c.call(sch::routine::last_digit, 0x10489a20);
        digit = std::int8_t(c.r(3));
    }
    if (digit == 3 || digit == 4) {
        const auto leg = frame.at(0x10c);  // the byte at +5 is stale, as in the original: the list copies all 16 bytes
        c.put32(leg, c.u32(match + fixture::competition_id));
        c.put8(leg + 4, c.u8(match + sch::field::stage));
        c.put16(leg + 6, c.u16(match + sch::field::half_34));
        c.put32(leg + 8, c.u32(match + fixture::home_id));
        c.put32(leg + 12, c.u32(match + fixture::away_id));
        c.set({{3, c.toc(toc::legs_list)}, {4, leg}, {5, 0x10}});
        c.call(list::append, 0x10489a64);
    }
    // The window to search by the fixture's kind: from `earliest` up to `until` (both stay the default, an empty window, for the
    // kinds that don't move).
    const auto at_planned = frame.at(planned_at);
    switch (std::int8_t(c.u8(match + sch::field::level))) {
    case 2: {
        if (c.u16(match + sch::field::end_year) != 0) {
            make_date(c, frame.at(0xc4), c.u16(match + sch::field::end_day), c.u16(match + sch::field::end_year), 0x10489aa4);
            assign(until, Date(c, frame.at(0xc4)));
        } else {
            assertion(c, frame, 0x10489ad4, 0x11c, 0xd4, 0x4f8,
                      {{22, object}, {23, match}, {28, c.toc(toc::today)}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
            call_date(c, sch::routine::add_weeks, 0x10489b20, {{3, frame.at(0xbc)}, {4, at_planned}, {5, 2}});
            assign(until, Date(c, frame.at(0xbc)));
        }
        const auto limit = whole(c, frame.at(until_at));
        call_date(c, sch::routine::add_weeks, 0x10489b58, {{3, frame.at(0xb4)}, {4, at_planned}, {5, 0x14}});
        if (later(limit, when(Date(c, frame.at(0xb4))))) {
            call_date(c, sch::routine::add_weeks, 0x10489bb4, {{3, frame.at(0xac)}, {4, at_planned}, {5, 4}});
            assign(earliest, Date(c, frame.at(0xac)));
        } else {
            call_date(c, sch::routine::add_days, 0x10489be0, {{3, frame.at(0xa4)}, {4, at_planned}, {5, 3}});
            assign(earliest, Date(c, frame.at(0xa4)));
        }
        break;
    }
    case 5:
        call_date(c, sch::routine::add_weeks, 0x10489c0c, {{3, frame.at(0x9c)}, {4, at_planned}, {5, 1}});
        assign(until, Date(c, frame.at(0x9c)));
        assign(earliest, planned);
        break;
    case 4:
    case 6:
        call_date(c, sch::routine::add_weeks, 0x10489c50, {{3, frame.at(0x94)}, {4, at_planned}, {5, 2}});
        assign(until, Date(c, frame.at(0x94)));
        call_date(c, sch::routine::add_days, 0x10489c78, {{3, frame.at(0x8c)}, {4, at_planned}, {5, 3}});
        assign(earliest, Date(c, frame.at(0x8c)));
        break;
    case 7:
    case 8:
    case 10:
        call_date(c, sch::routine::add_weeks, 0x10489ca4, {{3, frame.at(0x84)}, {4, at_planned}, {5, 1}});
        assign(until, Date(c, frame.at(0x84)));
        call_date(c, sch::routine::subtract_days, 0x10489ccc, {{3, frame.at(0x7c)}, {4, at_planned}, {5, 3}});
        assign(earliest, Date(c, frame.at(0x7c)));
        break;
    default:  // cases 0, 1, 3, 9 and a byte outside the table
        break;
    }
    // Two passes (the second asks the clash checks for their extra pass); in each, every weekday of the table in turn: step the
    // candidate date by four days from `earliest` while it is before `until`.
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (const auto weekday : weekdays) {
            if (weekday == -1) continue;
            assign(cursor, earliest);
            while (later(whole(c, frame.at(until_at)), when(cursor))) {
                call_date(c, sch::routine::nearest_weekday, 0x10489d44,
                          {{3, frame.at(cursor_at)}, {4, extend(weekday)}, {5, frame.at(candidate_at)}});
                call_date(c, sch::routine::add_days, 0x10489d54, {{3, frame.at(0x74)}, {4, c.toc(toc::today)}, {5, 2}});
                // Too soon (within two days of today) or past the window: next step.
                const auto soon = whole(c, frame.at(0x74));
                if (!later(soon, when(candidate)) && !later(when(candidate), whole(c, frame.at(until_at)))) {
                    c.put16(match + fixture::day, std::uint16_t(candidate.day()));
                    c.put16(match + fixture::year, candidate.year());
                    c.link(0x10489e28);
                    c.put8(match + fixture::day_slot, day_kind(c, c.u32(match + fixture::record), weekday));
                    const auto clashes = check_clashes(c, frame, object, match, pass == 1, 0x10489e50);
                    if (clashes.list == 0 && clashes.code == 0) return;  // a free date
                    destroy_if(c, clashes.list, 0x10489e74);
                    const auto code = c.i32(frame.at(0x38));
                    if (code == 1 || c.i8(match + sch::field::level) > code) return;
                }
                call_date(c, sch::routine::add_days, 0x10489ea8, {{3, frame.at(0x6c)}, {4, frame.at(cursor_at)}, {5, 4}});
                assign(cursor, Date(c, frame.at(0x6c)));
            }
        }
    }
    // No date found: the later of the fixture's date and today, two days on.
    const Date today(c, c.toc(toc::today));
    if (later(when(today), when(planned))) assign(planned, today);
    call_date(c, sch::routine::add_days, 0x10489fd8, {{3, frame.at(0x64)}, {4, at_planned}, {5, 2}});
    const Date moved(c, frame.at(0x64));
    assign(planned, moved);
    c.put16(match + fixture::day, std::uint16_t(planned.day()));
    c.put16(match + fixture::year, planned.year());
}

bool schedule_fixture(Cpu& c, std::uint32_t object, std::uint32_t match, bool first) {
    Frame frame(c, 0x104888f0, 0x110, {.first_gpr = 20});
    const auto depth = c.r(2) + std::uint32_t(toc::depth);  // a halfword in the TOC area
    const auto code_at = frame.at(0x38);
    // The registers the original holds at its assertion (its report saves them): r22 is the first clash list, once taken.
    std::uint32_t kind_word = c.r(31);
    // The registers the original holds through the routine (its callees' prologues save them: leftovers a later copy of a frame
    // buffer, like the news item's, can read). r20 and r22 take the clash lists, r31 the list kind, as it goes.
    c.set({{21, 0}, {23, c.toc(sch::cell::press)}, {24, c.toc(toc::manager)}, {25, c.toc(sch::cell::fixture_rules)},
           {26, c.toc(sch::cell::stats_owner)}, {27, buffer(c)}, {28, pool(c)}, {29, object}, {30, match}});
    c.put32(code_at, 0);
    if (first) c.put16(depth, 0);
    c.link(0x10488940);
    note_fixture_year(c, match);
    c.put16(match + sch::field::mark, 0xffff);
    const Date today(c, c.toc(toc::today));
    fixture_date(c, match, frame.at(0x44), 0x10488970);
    // A fixture dated today or earlier that still has no result (byte +0x43 -1) gets a new date.
    if (!later(when(Date(c, c.r(3))), when(today)) && c.i8(match + sch::field::score) == -1) {
        c.link(0x104889d8);
        replan_fixture(c, object, match);
    }
    // A club's fixture of its league or cup on a weekend day with no stage marks is moved to the club's preferred weekday.
    if (!(c.u8(match + sch::field::flags) & sch::field::moved_to_weekday)) {
        const auto home = c.u32(match + fixture::home);
        const auto competition = c.u32(match + fixture::record);
        if ((competition == c.u32(home + sch::club::league) || competition == c.u32(home + sch::club::cup)) &&
            c.i16(match + sch::field::half_32) == 0 && c.i16(match + sch::field::half_30) == 0 &&
            c.i8(match + sch::field::unmoved) == -1) {
            c.put8(match + sch::field::flags, c.u8(match + sch::field::flags) | sch::field::moved_to_weekday);
            const auto preferred = c.i8(c.u32(match + fixture::home) + sch::club::preferred_weekday);
            if (preferred == 4 || preferred == 5 || preferred == 6) {
                const auto own = frame.at(0x5c), moved = frame.at(0x54);
                fixture_date(c, match, own, 0x10488a7c);
                call_date(c, sch::routine::weekday, 0x10488a84, {{3, own}});
                const auto weekday = std::int8_t(c.r(3));
                if (preferred != weekday && (weekday == 5 || weekday == 6)) {
                    call_date(c, sch::routine::default_date, 0x10488aac, {{3, moved}});
                    call_date(c, sch::routine::nearest_weekday, 0x10488abc, {{3, own}, {4, extend(preferred)}, {5, moved}});
                    c.put16(match + fixture::day, std::uint16_t(Date(c, moved).day()));
                    c.put16(match + fixture::year, Date(c, moved).year());
                    call_date(c, sch::routine::weekday, 0x10488ad4, {{3, moved}});
                    set_slot(c, match, c.r(3), 0x10488ae4);
                    const auto clashes = check_clashes(c, frame, object, match, false, 0x10488afc);
                    c.set(20, clashes.list);
                    if (clashes.list != 0 || clashes.code != 0) {
                        // Back to the fixture's own day.
                        c.put16(match + fixture::day, std::uint16_t(Date(c, own).day()));
                        c.put16(match + fixture::year, Date(c, own).year());
                        call_date(c, sch::routine::weekday, 0x10488b28, {{3, own}});
                        set_slot(c, match, c.r(3), 0x10488b38);
                        destroy_if(c, clashes.list, 0x10488b50);
                    }
                }
            }
        }
    }
    bool added = false;
    if (c.i16(depth) < 10) {
        const auto clashes = check_clashes(c, frame, object, match, false, 0x10488b70);
        c.set(22, clashes.list);
        if (clashes.list != 0 || clashes.code != 0) {
            c.put16(depth, c.u16(depth) + 1);
            if (clashes.code == 0x14) {
                // The competition's own policy for a shared day (block 3c).
                c.set({{3, object}, {4, match}, {5, clashes.list}});
                c.link(0x10488bac);
                c.set(3, resolve_clash(c, object, match, clashes.list) ? 1u : 0u);
                destroy_if(c, clashes.list, 0x10488bc0);
                return true;
            }
            const auto level = c.i8(match + sch::field::level);
            const auto competition = c.u32(match + fixture::record);
            if ((level == 1 || level == 9) && competition != 0 && c.u32(c.toc(toc::competitions)) != 0) {
                // The competition's callback (virtual slot +0x6c, through the glue) may refuse the clash.
                const auto owner = c.u32(c.u32(c.toc(toc::competitions)) + c.u32(competition) * 4);
                if (owner != 0) {
                    c.set({{3, owner}, {4, match}, {12, c.u32(c.u32(owner) + 0x6c)}});
                    c.call(sch::routine::glue, 0x10488c20);
                    c.set(2, c.u32(frame.at(0x14)));
                    if (!answer(c)) {
                        destroy_if(c, clashes.list, 0x10488c40);
                        return false;
                    }
                }
            }
            if (clashes.code >= std::int32_t(c.i8(match + sch::field::level))) {
                // Too important a clash for this date: plan another one and add again.
                destroy_if(c, clashes.list, 0x10488c70);
                c.set({{3, cell_object(c, sch::cell::stats_owner)}, {4, c.u32(match + fixture::record)}});
                c.call(sch::routine::stats_blocked, 0x10488c7c);
                if (answer(c)) return false;
                c.link(0x10488c98);
                replan_fixture(c, object, match);
                c.link(0x10488ca8);
                return schedule_fixture(c, object, match, false);
            }
            // Add the fixture here and move the fixtures it clashed with (or note why they stay).
            c.link(0x10488ccc);
            add_fixture(c, object, match);
            added = true;
            if (clashes.list != 0) {
                const auto copy = frame.at(0x84);
                c.put32(clashes.list + list::cursor, c.u32(clashes.list + list::head));
                for (;;) {
                    c.set(3, clashes.list);
                    c.call(list::next, 0x10488da0);
                    const auto other = c.r(3);
                    c.set(20, other);
                    if (other == 0) break;
                    c.set({{3, cell_object(c, sch::cell::fixture_rules)}, {4, c.u32(other + fixture::record)}});
                    c.call(sch::routine::is_rule_fixture, 0x10488cf0);
                    if (answer(c)) {
                        c.set({{3, cell_object(c, sch::cell::fixture_rules)}, {4, other}, {5, 0}});
                        c.call(sch::routine::fixture_rules_note, 0x10488d08);
                    } else if (c.u8(other + sch::field::level) == 9) {
                        c.link(0x10488d24);
                        remove_fixture(c, object, other);
                    } else {
                        c.set({{3, cell_object(c, sch::cell::stats_owner)}, {4, c.u32(match + fixture::record)}});
                        c.call(sch::routine::stats_blocked, 0x10488d34);
                        if (answer(c)) return false;
                        c.set({{3, copy}, {4, other}, {5, fixture::size}});
                        c.call(sch::routine::memcpy, 0x10488d54);
                        c.link(0x10488d60);
                        if (remove_fixture(c, object, other)) {
                            c.link(0x10488d74);
                            replan_fixture(c, object, copy);
                            c.link(0x10488d84);
                            schedule_fixture(c, object, copy, false);
                        }
                        c.link(0x10488d98);
                        note_clash(c, cell_object(c, toc::manager), copy, match, 0);
                    }
                }
            }
            destroy_if(c, clashes.list, 0x10488dbc);
        }
    }
    if (c.u16(match + fixture::year) == c.u16(object + season::year)) {
        c.set({{3, c.u32(match + fixture::record)}, {4, match}});
        c.call(routine::competition_kind, 0x10488dd8);
        kind_word = c.r(3);
        c.set(31, kind_word);
        c.link(0x10488dec);
        note_national_absences(c, match);
        c.set(3, c.u32(match + fixture::home));
        c.call(sch::routine::club_is_national, 0x10488df4);
        if (answer(c)) {
            c.set(3, c.u32(match + fixture::away));
            c.call(sch::routine::club_is_national, 0x10488e04);
            if (answer(c) && c.i8(match + sch::field::score) == -1) {
                const auto competition = c.u32(match + fixture::record);
                const auto id = c.u32(competition);
                if (id != cell_object(c, sch::cell::friendly_a) && id != cell_object(c, sch::cell::friendly_b) &&
                    (c.u8(match + sch::field::flags) >> 6) == 0) {
                    c.set(3, cell_object(c, sch::cell::press));
                    c.call(sch::routine::press_busy, 0x10488e58);
                    bool note = !answer(c);
                    if (!note) {
                        c.set({{3, cell_object(c, sch::cell::fixture_rules)}, {4, c.u32(match + fixture::record)}});
                        c.call(sch::routine::is_rule_fixture, 0x10488e6c);
                        note = answer(c);
                    }
                    if (note) {
                        c.set({{3, cell_object(c, sch::cell::stats_owner)}, {4, match}});
                        c.call(sch::routine::stats_add, 0x10488e80);
                    }
                }
                c.set({{3, cell_object(c, sch::cell::press)}, {4, match}});
                c.call(sch::routine::press_note, 0x10488e8c);
            }
        }
        const auto kind = std::int8_t(kind_word);
        if (kind == 3 || kind == 5) {
            c.set({{3, object}, {4, match}});
            c.link(0x10488eac);
            settle_after_add(c, object, match);
        }
    }
    if (added) return true;
    if (c.u16(match + fixture::year) == c.u16(object + season::year)) {
        c.set({{3, day_list(c, object, c.u16(match + fixture::day), c.u8(match + fixture::day_slot), std::int8_t(kind_word))},
               {4, match}, {5, fixture::size}});
        c.call(list::append, 0x10488efc);
        return c.r(3) != 0;
    }
    // Another year: the next season object (re-targeted, or created), which adds the fixture.
    const auto year = c.u16(match + fixture::year);
    auto next = c.u32(object + season::next);
    if (next == 0 || year != c.u16(next + season::year)) {
        if (next != 0) {
            c.set({{3, next}, {4, year}});
            c.link(0x10488f34);
            c.set(3, season_retarget(c, next, year) ? 1u : 0u);
        } else {
            c.set(3, season::size);
            c.call(routine::allocate, 0x10488f40);
            const auto created = c.r(3);
            if (created != 0) {
                c.set({{4, year}, {5, object}, {6, 0}});
                c.link(0x10488f58);
                c.set(3, season_construct(c, created, year, object, 0));
            }
            c.put32(object + season::next, created);
            if (c.u32(object + season::next) == 0) {
                assertion(c, frame, 0x10488f7c, 0x64, 0x4c, 0x2e6,
                          {{20, created}});
                return false;
            }
        }
    }
    next = c.u32(object + season::next);
    c.link(0x10488fd4);
    schedule_fixture(c, next, match, false);
    return true;
}
}

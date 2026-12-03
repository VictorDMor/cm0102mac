#pragma once
// The league engine's profile types, record views and shared pieces (league_engine.hpp has the roles).
//
// A Profile is Binding + Rules:
//  - Binding ties a profile to the shipped binary and to nothing else: its routines' entries (the return addresses of
//    the original's call sites and the assertion sites are offsets from them), TOC slots (vtable, string pool, the
//    division ids it links), pool offsets of its texts and club names, and the assertion lines. An authored
//    competition reuses a family's binding.
//  - Rules are the football: club count, the season's format, the calendar, the playoff stages, the preset fixtures
//    and the named policies where the clones differ in logic. Plain constexpr data for the original competitions
//    (league_engine_italy.cpp), typed so that an authored-pack compiler can fill the same structs. A role reads them
//    through `season_rules`, i.e. competition_rules(state, competition, season) with the league object's own year:
//    with the historical rules off (or no timeline entry) that is the profile's original data.
#include "league_engine.hpp"
#include "league_base_detail.hpp"
#include "owner_in_place.hpp"
#include "season_competition_rules.hpp"
#include <array>
#include <cstddef>
#include <exception>
#include <span>
#include <string_view>

namespace cm::aot::league_engine {
using guest::Cpu;
namespace competition = comp::competition;
namespace league = league_base::league;

// ---- Rules -------------------------------------------------------------------------------------------------------

// A calendar day as DATE.CPP takes it: day of month, zero-based month, whether it falls in the season's second year,
// and the weekday rule (0x107156f0's argument: the weekday the date moves to).
struct Day {
    std::uint8_t day, month;
    bool next_year;
    std::uint8_t weekday;
};
// A match slot of a league round (0x104a9890): three signed bytes and a word. The original's rounds all have one,
// unscheduled.
struct MatchSlot {
    std::int16_t first;
    std::int8_t second, third;
    std::uint32_t tail;
};
inline constexpr MatchSlot unscheduled[] = {{-1, -1, -1, 0}};
// A round of the league table (0x104a9810): the date, the round's kind (1 a weekend round, 2 midweek: inferred) and
// its match slots.
struct LeagueRound {
    Day date;
    std::uint8_t kind;
    std::span<const MatchSlot> slots = unscheduled;
};
// The format fields of a knockout round row (0x78 bytes, cup_base_detail.hpp's Round; european_cup_calendar.cpp
// `format_round` writes the same fields). Names are CUP.CPP's where it has one.
struct RoundFormat {
    std::uint16_t label, index, field_0c, flags, field_10;
    std::uint8_t byte_18;
    std::uint16_t entrants, ties, field_1e, field_20;
    std::uint8_t byte_22, leg_rule, byte_24;
    std::array<std::uint32_t, 3> prizes;
};
// A knockout round of a playoff stage: the draw date (0x104854f0), the fixture date with its kind and word
// (0x10485570), then the format.
struct KnockoutRound {
    Day draw, fixture;
    std::uint8_t fixture_kind;
    std::uint32_t fixture_tail;
    RoundFormat format;
};
// What a playoff stage decides. It picks the club_event outcome, the fate texts and the move places.
enum class StagePurpose : std::uint8_t {
    promotion,   // the winner goes up (club_event 1: promoted, 2 or -1: beaten)
    relegation,  // the loser goes down (club_event 1: stays, 2 or -1: relegated)
};
// A playoff stage (a CUP_STAGE object, 0x104bc3c0). `places` are the standings rows (0-based) of its clubs in
// entry order; the same bytes are the stage's seeds (its 0x54 stack argument). `type`, `extra` and `region` are its
// stack arguments +0x38, +0x3c and +0x44 (cup_stage_lifetime.cpp); `code` is the stage's code (stage_calendar).
struct PlayoffStage {
    StagePurpose purpose;
    std::uint16_t code;
    std::span<const KnockoutRound> rounds;
    std::array<std::uint8_t, 4> places;
    std::uint8_t type, extra, region;
};
// The season's format, written by configure (+0x94). Field names from league_base_detail.hpp.
struct TableRules {
    std::uint16_t legs;   // +0x3c: how often each pair meets (inferred)
    std::uint8_t type;    // +0x42
    std::uint8_t win_points, draw_points, byte_c6;
    std::array<std::uint8_t, 3> tie_breaks;  // +0xc7..+0xc9 (league_base::table::tie_break)
    std::uint8_t automatic_promotion, playoff_clubs, byte_c2, relegation;
    std::uint8_t bench, substitutions;       // +0x46, +0x47
    std::uint16_t flags;                     // or-ed into +0xdc
};
// The first season's fixture list by club name: `pairings` holds the same number of matches for each date, in the
// order the original files them (the home club first).
struct PresetDate {
    std::uint8_t day, month;
    std::uint16_t year;
};
struct Pairing {
    std::string_view home, away;
};
struct PresetFixtures {
    std::span<const PresetDate> dates;
    std::span<const Pairing> pairings;
};
// The statistics row bytes result_points (+0x70) writes (inferred: the table's zone marks). With kind -1 the second
// byte moves to the first place of the band it is in and the third to the last; with kind 1 the second byte's 1 and
// 2 become `promoted`'s two values; with kind 0 all three move on by one.
struct Band {
    std::uint8_t first, end;  // [first, end)
};
struct ResultMarks {
    std::array<Band, 2> bands;
    std::array<std::uint8_t, 2> promoted;
};
// Policies: where the clones differ in logic rather than data.
enum class ChampionCup : std::uint8_t {
    none,
    enters,  // the champion fills the first free one of the first two entrant rows of the cup Binding::champion_cup names
};
enum class MovePlaces : std::uint8_t {
    table,              // the base class's places (0x104aa340): the standings row + 1
    promotion_playoff,  // the same, then the first playoff stage's entrants: its winner 2, the runner-up 3, the rest from 4
};
struct Rules {
    std::int16_t clubs;
    TableRules table;
    std::uint16_t league_code;  // the table's code (stage_calendar's code for stage -1)
    std::span<const LeagueRound> calendar;
    std::span<const PlayoffStage> stages;
    PresetFixtures presets;
    ChampionCup champion;
    MovePlaces moves;
    ResultMarks marks;
};

// What every Rules must satisfy for the roles to run (checked at compile time for the checked-in profiles; an
// authored-pack compiler must check it too). The preset fixtures file the same number of matches on each date.
constexpr bool valid(const Rules& rules) {
    const auto& presets = rules.presets;
    if (presets.dates.empty() != presets.pairings.empty()) return false;
    if (!presets.dates.empty() &&
        (presets.pairings.size() < presets.dates.size() || presets.pairings.size() % presets.dates.size() != 0))
        return false;
    return rules.clubs > 0;
}

// ---- Binding -----------------------------------------------------------------------------------------------------

enum class Role : std::uint8_t {
    construct, destroy, new_season, advance_stage, create_playoff_stages, stage_calendar, club_event,
    describe_fixture, result_points, configure, prepare_moves, collect_clubs, preset_fixtures,
};
inline constexpr std::size_t role_count = std::size_t(Role::preset_fixtures) + 1;
// A competition the league links to (configure's +0x1c and +0x20): the word in a TOC cell, or -1 for slot 0. With a
// nonzero `nation_flag` the link exists only when the record's nation has that bit of its byte +0x120 (the nation's
// loaded levels, comp_detail.hpp descriptor::nation_loaded), else -1.
struct Link {
    std::int32_t slot;
    std::uint8_t nation_flag = 0;
};
// Offsets of the module's string pool.
struct PoolText {
    std::uint16_t file, format, title;  // the assertion report's
    std::uint16_t promotion, relegation;  // "{}<%s - Team Name(e.g.Brighton)>{} win promotion" / "... relegated"
    std::uint16_t preset_count;  // "i == ( no_dates * ( no_teams / 2 ) )"
};
// A club name of the pool the preset fixtures pass (0x104aab30 compares the clubs' names with it).
struct PooledName {
    std::string_view name;
    std::uint16_t offset;
};
// Source lines of the assertions, per site.
struct AssertionLines {
    std::array<std::uint16_t, 5> construct;  // configure, collect_clubs, set_up, sort_standings, the statistics object
    std::array<std::uint16_t, 3> calendar;   // the table's schedule, the first and the second stage's
    std::uint16_t collect_clubs;
    std::array<std::uint16_t, 4> new_season;  // configure, collect_clubs, set_up, sort_standings
    std::uint16_t advance_stage;
    std::array<std::uint16_t, 3> playoff;  // the clubs array, the first stage, the second stage
    std::uint16_t preset_allocation, preset_count;
};
struct Binding {
    std::array<std::uint32_t, role_count> entries;  // 0: the profile has no routine of its own for the role
    std::int32_t vtable_slot, pool_slot;
    std::int32_t division_slot;  // the cell of the division's id (collect_clubs)
    Link parent, next;
    std::int32_t champion_cup_slot;  // the cell of the champion's cup id; 0: none
    // The playoff routine of a clone without the champion step is that many bytes shorter before its first call.
    std::int32_t playoff_shift;
    // The offset of the return address of configure's calendar call (the clones' configure differ in length).
    std::uint16_t configure_calendar_back;
    // Whether the clone's configure holds the two links and the playoff byte in r8, r9 and r10 at its calendar call
    // (they reach the virtual call as arguments); C1B's keeps the caller's there.
    bool configure_link_registers;
    // The TOC data (r2 + offset, two halfwords) the playoff routine copies as the first stage's seed bytes: the shipped
    // first stage's places. Read there (it is guest memory) while the season's first stage has the shipped places.
    std::int32_t first_seeds;
    // The order the last playoff stage frees its two blocks: the clubs then the schedule, except C1B's (the schedule
    // first). It is the allocator's order of releases, so later allocations can see it.
    bool schedule_freed_first;
    PoolText text;
    std::span<const PooledName> names;
    AssertionLines lines;

    constexpr std::uint32_t entry(Role role) const { return entries[std::size_t(role)]; }
};

struct Profile {
    Binding binding;
    RuleCompetition competition;
    const Rules* original;
    // The profile's Rules in a resolved rule set (season_competition_rules.hpp).
    const Rules* (*select)(const CompetitionRules&);
};

// The Rules of the season the league object is in (its year halfword), as the registry resolves them.
const Rules& season_rules(Cpu&, const Profile&, std::uint32_t league);
// The guest address of a pool name the binding lists (a logic error for a name it does not).
std::uint32_t pooled_name(Cpu&, const Profile&, std::string_view name);

// ---- The guest stack ----------------------------------------------------------------------------------------------

// The guest stack a native role still needs: room below the caller's stack pointer for the buffers and stack
// arguments its callees read through the stack pointer, the size of the original's frame (so that the assertion
// buffers and the arguments sit where the original's do). Nothing is saved in it: stack bytes are free under the
// per-reader contract except where a reader is named (describe_fixture). It writes the back chain, as `stwu` does,
// and puts the stack pointer and the link register back when the role returns (not while an exception unwinds, as
// guest::Frame).
class StackFrame {
public:
    StackFrame(Cpu& c, std::uint32_t size)
        : c_(c), caller_(c.sp()), size_(size), lr_(c.lr()), exceptions_(std::uncaught_exceptions()) {
        c.put32(caller_ - size, caller_);
        c.set(1, caller_ - size);
    }
    ~StackFrame() {
        if (std::uncaught_exceptions() != exceptions_) return;
        c_.set(1, caller_);
        c_.set_lr(lr_);
    }
    StackFrame(const StackFrame&) = delete;
    StackFrame& operator=(const StackFrame&) = delete;
    // An address in the frame, as the original's `offset(r1)`.
    std::uint32_t at(std::uint32_t offset) const { return caller_ - size_ + offset; }

private:
    Cpu& c_;
    std::uint32_t caller_, size_, lr_;
    int exceptions_;
};

// The original's assertion report at `site` (the offset of its `bl 0x10739890` from the role's entry), with the
// module's pool and the two buffers at the frame offsets the original passes. It clears the success flag.
inline void report(Cpu& c, const Profile& p, const StackFrame& frame, std::uint32_t site, std::uint32_t name,
                   std::uint32_t extension, std::uint32_t line) {
    const auto pool = c.toc(p.binding.pool_slot);
    const auto& text = p.binding.text;
    guest::report_assertion(c, {site, pool + text.file, pool + text.format, pool + text.title, frame.at(name),
                                frame.at(extension), line});
}

// `bl target` from the original's call site whose next instruction is `back`, made as the original's page makes it:
// the target's C++ owner in place when the generator calls that entry so (owner_in_place.hpp: LEAGUE.CPP, CUP.CPP,
// CUP_STAGE.CPP, COMP.CPP, COMP_UTIL.CPP, delete[], the assert; an owner may decline, under a checker for one), else
// through the dispatcher. The callee's r3.
inline std::uint32_t call(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.link(back);
    c.s.pc = target;
    if (!run_owner_in_place(c.s, target)) {
        c.call(target, back);
        return c.r(3);
    }
    if (c.s.pc != back) run_until(c.s, back);
    return c.r(3);
}

// TOC slots and routines every profile shares.
namespace toc {
inline constexpr std::int32_t competitions = comp::toc::competitions, clubs = comp::toc::clubs,
                              club_count = comp::toc::club_count, text = comp::toc::text,
                              history = -0x7b48,     // the staff history manager (league_base_news_detail.hpp)
                              officials = -0x7428,   // OFFICIALS_MANAGER's object (0x102d46c0's r3)
                              preset_constructor = -0x5ff0;  // the preset fixture row's constructor (0x108baeec)
}
namespace callee {
inline constexpr std::uint32_t
    allocate_object = 0x10773520, free_object = 0x107735a0, allocate_block = 0x10775130, free_block = 0x10775170,
    allocate_array = 0x107735f0,   // new[] with a 16-byte header
    construct_array = 0x10773150,  // (block, constructor, destructor, size, count): the array after the header
    release_array = 0x10773610,    // delete[] of such an array (its header's address)
    assert_text = 0x107755c0,      // (text, file, line)
    stats_construct = 0x104533a0, stats_destroy = 0x104536c0, stats_reset = 0x104564a0, stats_row = 0x10459b50,
    staff_title = 0x10381b70,      // (history, club, record): the staff of a champion (inferred)
    staff_promotion = 0x103822e0,  // (history, club, record, share): a promotion (inferred)
    staff_relegation = 0x10382e50, // (history, club, record): a relegation (inferred)
    staff_honour = 0x10384500,     // (history, club, record, three values) (inferred)
    staff_final_defeat = 0x103846e0,  // (history, club, record, two fixture halfwords, a share) (inferred)
    officials_season = 0x102d46c0, // (officials, record)
    format = 0x10727890, set_text = 0x1074b830, append_link = 0x1074bab0,
    // Other modules' routines, rewritten but called through the dispatcher as the original's `bl`: the checker runs the
    // generated bodies of every module but this one, and a typed C++ call would compare those (their reads' order on a
    // faulting path, their answered calls) with their C++ rather than with this routine's original.
    league_construct = 0x1049e4f0, league_destroy = 0x1049e600, sort_standings = 0x1049eb30, set_up = 0x104a00a0,
    place_club = 0x104a60e0, free_standings = 0x104a6660, touch_clubs = 0x104aa3a0, preset_fixture = 0x104aab30,
    round_date = 0x104a9810, match_slot = 0x104a9890, draw_date = 0x104854f0, fixture_date = 0x10485570,
    stage_construct = 0x104bc3c0, advance_round = 0x1047ef50, fate_text = 0x10450030, interpolated_share = 0x10476780;
}
// The base competition's success flag (cleared by every assertion).
inline constexpr std::int32_t success_slot = comp::toc::success;

// A standings row's club (word +0) and its mark (signed byte +0x40: what the league decided for the club).
inline constexpr std::uint32_t standing_mark = 0x40;
// A club row's fields the roles read: its division record (+0x30), the record it is placed in (+0x34) and its final
// place byte (+0x23c, league_base::mark_clubs_of_competition).
namespace club {
inline constexpr std::uint32_t division = 0x30, placed_in = 0x34, place = 0x23c, name = 0x221, name_gender = 0x23b,
                               size = 0x248;
}
// A cup stage's entrant row (cup_base_detail.hpp's Entrant: 8 bytes, the club then its state byte at +5 here).
namespace entrant {
inline constexpr std::uint32_t table = 0xa4, club = 0x00, state = 0x05, size = 8;
}
inline constexpr std::uint32_t cup_stage_size = 0xb4, statistics_size = 0x634, preset_row = league::preset_fixture_row;
}

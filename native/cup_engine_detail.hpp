#pragma once
// The cup engine's profiles: a Profile is a Binding (where the cup's routines, TOC cells, call sites and frames are in the shipped
// binary) and its Rules (rounds, entrants, entry rules, prizes, match rules, named policies), resolved per season through
// competition_rules (EnglishCupRules). Role code reads only these; it never tests which profile it runs.
#include "cup_engine.hpp"
#include "comp_detail.hpp"
#include "competition_engine_common.hpp"
#include "season_competition_rules.hpp"
#include <array>
#include <optional>
#include <span>

namespace cm::aot::cup_engine {
using competition_engine::AssertionText;
using competition_engine::Check;
using competition_engine::Day;
using competition_engine::RoleSites;
using competition_engine::RoundFormat;
using competition_engine::Site;
using competition_engine::StackFrame;

// ---- Rules --------------------------------------------------------------------------------------------------------------

// A knockout round as stage_calendar writes it (a 0x78-byte row, cup_base_detail.hpp's Round): the draw date (0x104854f0), the
// fixture date with its kind and stacked word (0x10485570), the format fields, and the +0x12 halfword (the second leg's rules;
// `no_field_12` where the cup's code leaves it unwritten); `per_extra`: what each club the binding's extra byte counts (the League
// Cup's European entrants, who join later) adds to +0x1a, +0x1c, +0x1e and +0x20 (the format holds the value for none).
inline constexpr std::int32_t no_field_12 = -1;
struct CupRound {
    competition_engine::KnockoutRound round;
    std::int32_t field_12;
    std::array<std::int8_t, 4> per_extra;
};
// A round of today's CupRoundRules (season_competition_rules.hpp) as the cup engine's: the mapping
// apply_cm0001_conference_cup_rounds writes (eng_conference_cup.cpp).
constexpr CupRound cup_round(const CupRoundRules& r, unsigned index) {
    const auto day = [](const CupDate& d) {
        return Day{std::uint8_t(d.day), std::uint8_t(d.month), d.next_year != 0, std::int8_t(d.weekday_rule)};
    };
    RoundFormat format{std::uint16_t(r.label), std::uint16_t(index), 0, std::uint16_t(r.draw_flags),
                       std::uint16_t(r.first_leg_rules), std::uint8_t(r.date_rule), std::uint16_t(r.entrants),
                       std::uint16_t(r.ties), std::uint16_t(r.direct_entrants), std::uint16_t(r.first_direct_entrant), 0,
                       std::uint8_t(r.leg_rule), std::uint8_t(r.days_between_legs), {0, r.field_70, 0}};
    return {{day(r.main_date), day(r.second_date), std::uint8_t(r.second_date_mode), 0, format},
            std::int32_t(std::uint16_t(r.second_leg_rules)), {}};
}

// The pyramid levels of the cup's nation (1 the top division ... 6 the lower division); the Binding maps them to TOC cells.
inline constexpr unsigned level_count = 6;
// Competitions an entry rule names besides the levels.
enum class Competition : std::uint8_t { level_1, fa_cup };

// One source of entrants; the rules apply them in order, each appending rows.
struct EntryRule {
    enum class Kind : std::uint8_t {
        // The club at `place` of `competition` (COMP_UTIL 0x10463a90); with `same_place` >= 0, when it equals the previous row's
        // club, the club at `same_place` of `same_competition` instead. A missing club fails with an assertion (return 0).
        placed,
        // Up to `pool` clubs of the cup's nation in no level 1..`level`, in database order, of which COMP_UTIL 0x104635b0 draws
        // `take` (the RNG): the non-league qualifiers.
        random_outside,
        // The clubs of `level` in database order until the entrants are complete; complete or not decides the result (1 or 0).
        // With `defer_european`, a club in a European competition (+0x14 != -1) is left to `deferred_european`; with a nonzero
        // `seed_by_previous[n]`, a club whose previous division (+0x34) was level n + 1 is seeded that base minus its previous
        // place (+0x23c; the first seeded level that matches), the others 0.
        division,
        // The clubs of levels 1..`level` in a European competition (+0x14 != -1), in database order until the entrants are
        // complete, seeded `seed`, each counted in the binding's extra byte, which is capped at `cap` when the entrants are complete.
        deferred_european,
        // Up to `pool` clubs of `level` and the cup's nation, sorted by rank (CM00/01's sort), the first tenth shuffled by pairs
        // of draws (0x10209d10), the first `take` entered; fewer than `take` fails; on a new season, fewer than `need` clubs at
        // `need_level` fails before drawing.
        ranked_draw,
        // Exactly the entrants from `level`: promoted clubs (no previous level, or level `from_below`) first, those who came down
        // from `from_above` last, the rest by rank (+0x23c); another count fails.
        moved_order,
    } kind;
    Competition competition = Competition::level_1, same_competition = Competition::level_1;
    std::int8_t place = 0, same_place = -1;
    std::uint8_t level = 0, from_below = 0, from_above = 0, need_level = 0;
    std::uint16_t pool = 0, take = 0, need = 0;
    bool defer_european = false;
    std::array<std::uint8_t, level_count> seed_by_previous{};
    std::uint8_t seed = 0, cap = 0;
};
// The entrant rows' order once the rules have run: as appended, or sorted by their seed byte (the game's comparator, the binding's
// `entrant_order_cell`) and then each row's byte the club's tier (`tier[n]` for a club of level n + 1, the first nonzero that
// matches, else `other_tier`).
enum class EntrantSort : std::uint8_t { appended, by_seed_then_tier };
struct EntrantOrder {
    EntrantSort sort = EntrantSort::appended;
    std::array<std::uint8_t, level_count> tier{};
    std::uint8_t other_tier = 0;
};
// When a season's entrants, rounds and fixture tree are set up: by construct and new_season (`at_construct`), or by the daily on
// the first morning of the season's year (`season_year_start`: construct and new_season then only allocate the entrant rows, the
// object's +0x45 marks the season set up, and the ranking (vt +0x64) waits for the daily too).
enum class SetupPolicy : std::uint8_t { at_construct, season_year_start };

// Which result a failed entry rule's caller sees: the assertion's 0 (or the allocation's -1), or, for the 00/01 rules, the
// entrants released and -1 on a new season (which tests for a negative) else 0.
enum class EntryFailure : std::uint8_t { assertion, release };
// Where calls an authored rule makes return: the listing's call sites, or the routine's exit (as the generator hooks that ran
// the 00/01 rules inside the original's routines: their calls carry those return addresses).
enum class RuleSites : std::uint8_t { listing, exit };

struct Rules {
    std::span<const CupRound> rounds;
    std::uint16_t entrants;
    std::span<const EntryRule> entry;
    EntryFailure failure = EntryFailure::assertion;
    RuleSites sites = RuleSites::listing;
    EntrantOrder order{};
    SetupPolicy setup = SetupPolicy::at_construct;
    std::uint32_t prize;                              // configure's +0x28
    std::optional<std::uint8_t> bench, substitutes;  // construct's +0x46 / +0x47 (none: the base CUP's)
    // Load policy: a career saved without this cup (a 00/01 career from before the Conference Cup) builds no object: construct
    // returns null when the England builder restores a career and the save held none.
    bool absent_from_old_saves = false;
};

// ---- Binding ------------------------------------------------------------------------------------------------------------

// What a failed set-up step is: a negative result (the Charity Shield) or zero (the FA Trophy).
enum class SetupTest : std::uint8_t { negative, zero };
inline constexpr std::int64_t leave = INT64_MIN;  // a register the binding does not set
struct Binding {
    std::array<std::uint32_t, role_count> entries;
    std::int32_t vtable_slot, pool_slot;
    AssertionText text;  // offsets of the file name, format and title in the pool
    const std::array<RoleSites, role_count>& sites;
    SetupTest setup_test;
    std::array<std::int64_t, 5> start_registers;  // r5..r9 at construct's vt +0x20, as the original's stores leave them
    // r4..r10 as stage_calendar's last format stores leave them at return (the rest: the last date call's), for the listing's sites.
    std::array<std::int64_t, 7> calendar_registers;
    // The TOC cells of the pyramid levels 1..6 and of the competitions entry rules name.
    std::array<std::int32_t, level_count> level_cells;
    std::int32_t fa_cup_cell;
    // The cell holding the competition id whose cup object takes the profile's `alternate` rules (the 00/01 Conference Cup), and
    // the cell with the number of competition records it must be below.
    std::int32_t alternate_record_cell, record_count_cell;
    std::uint32_t exit;  // the select_entrants epilogue (RuleSites::exit) and the stage_calendar one
    std::uint32_t calendar_exit;
    // The bytes the cup adds to the base CUP's object (0: none), which load_extra/save_extra read and write: the League Cup's +0xb4,
    // its European entrants (EntryRule::deferred_european), one byte.
    std::uint32_t extra = 0, extra_size = 0;
    // The TOC cell of the comparator descriptor EntrantSort::by_seed_then_tier sorts with (qsort 0x10768300).
    std::int32_t entrant_order_cell = 0;
    std::uint32_t entry(Role role) const { return entries[std::size_t(role)]; }
};

struct Profile {
    Binding binding;
    RuleCompetition competition;
    // The rules of the season `rules` resolved, for the profile's main object or its alternate one (null: the original's).
    const Rules* (*select)(const CompetitionRules&, bool alternate);
    const Rules* original;
};

// ---- Helpers ------------------------------------------------------------------------------------------------------------

// The rules of the season the object is in (its year +0x40), for its record.
const Rules& season_rules(Cpu&, const Profile&, std::uint32_t object);

namespace callee {
inline constexpr std::uint32_t
    cup_construct = 0x10478f20, cup_destroy = 0x10478f70, allocate_object = 0x10773520, free_object = 0x107735a0,
    allocate_block = 0x10775130, free_block = 0x10775170, stats_construct = 0x104533a0, stats_destroy = 0x104536c0,
    stats_reset = 0x104564a0, draw_date = 0x104854f0, fixture_date = 0x10485570, placed_club = 0x10463a90,
    pick_clubs = 0x104635b0, draw_index = 0x10209d10, glue = comp::callee::pointer_glue, allocate_zeroed = 0x10775200,
    read_block = 0x10775fe0, write_block = 0x10776360, sort = 0x10768300, cup_daily = 0x10482ca0;
}
inline constexpr std::uint32_t statistics_size = 0x634, entry_size = 8, round_size = 0x78, club_size = 0x248;
namespace toc {
inline constexpr std::int32_t clubs = -0x7be8, club_count = -0x7b50, records = -0x7bbc, success = -0x7bac;
// The game's state (its word +0x4b2: the current year), which SetupPolicy::season_year_start compares the cup's year with.
inline constexpr std::int32_t game = -0x7a48;
inline constexpr std::uint32_t game_year = 0x4b2;
}

struct Calls {
    Cpu& c;
    const Profile& p;
    Role role;
    std::uint32_t at(std::uint32_t target, std::size_t nth = 0) const {
        return competition_engine::site_back(p.binding.sites[std::size_t(role)], p.binding.entry(role), target, nth);
    }
    std::uint32_t operator()(std::uint32_t target, std::size_t nth, std::initializer_list<std::uint32_t> arguments = {}) const {
        return competition_engine::call(c, target, at(target, nth), arguments);
    }
    std::uint32_t virtual_call(std::uint32_t slot, std::size_t nth, std::initializer_list<std::uint32_t> arguments) const {
        return comp::virtual_call(c, slot, at(callee::glue, nth), arguments);
    }
};
inline StackFrame role_frame(Cpu& c, const Profile& p, Role role) { return StackFrame(c, p.binding.sites[std::size_t(role)].frame); }
inline void report(Cpu& c, const Profile& p, const StackFrame& frame, Role role, std::size_t nth) {
    const auto pool = c.toc(p.binding.pool_slot);
    const auto& text = p.binding.text;
    competition_engine::report_check(c, p.binding.sites[std::size_t(role)], p.binding.entry(role), nth,
                                     {pool + text.file, pool + text.format, pool + text.title}, frame.at(0));
}
}

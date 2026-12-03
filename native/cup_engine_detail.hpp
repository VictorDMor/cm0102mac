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
// `no_field_12` where the cup's code leaves it unwritten), the +0x14 word (`no_field_14` likewise); for +0x1a, +0x1c, +0x1e and
// +0x20 (the format holds the value for none): `per_extra`, what each club the binding's count byte counts adds (the League Cup's
// European entrants, who join later; the FA Cup's club world championship entrants), and `per_club`, what each of the object's
// clubs (+0x3e) adds; with `has_withdrawn`, the values `withdrawn` instead while the binding's withdrawn byte is 1.
inline constexpr std::int32_t no_field_12 = -1;
inline constexpr std::int64_t no_field_14 = -1;
struct CupRound {
    competition_engine::KnockoutRound round;
    std::int32_t field_12;
    std::int64_t field_14;
    std::array<std::int8_t, 4> per_extra, per_club;
    std::array<std::uint16_t, 4> withdrawn;
    bool has_withdrawn;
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
            std::int32_t(std::uint16_t(r.second_leg_rules)), no_field_14, {}, {}, {}, false};
}

// The pyramid levels of the cup's nation (1 the top division ... 6 the lower division); the Binding maps them to TOC cells.
inline constexpr unsigned level_count = 6;
// Competitions an entry rule names besides the levels.
enum class Competition : std::uint8_t { level_1, fa_cup, fa_trophy };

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
        // The qualifiers (the FA Cup's, before the four divisions): `take` of up to `pool` clubs of the cup's nation in no level
        // 1..`level` (drawn by COMP_UTIL 0x104635b0), `take_level` clubs of `level` (two drawn ones moved to the list's end
        // first), then the winner and runner-up of `competition` (places 0 and 1) when the nation's record flag
        // (Rules::finalists_flag) is set or in Rules::finalists_season, else the club table's first club if in `level` (the
        // original's search never moves on). A finalist outside the levels leaves the pool and takes one of `take`; one of
        // `level` leaves that list and takes one of `take_level`. The lists live in the role's frame, where the original's are.
        qualifiers,
        // `swaps` swaps of two of the last `pool` rows (two pooled draws each, below `pool`).
        shuffle_tail,
        // The clubs Rules::held names (the club world championship's), as many as its count byte holds.
        held_entrants,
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
    // division: skip the qualifiers' finalists, and the clubs Rules::held names.
    bool exclude_finalists = false, exclude_held = false;
    std::uint16_t take_level = 0, swaps = 0;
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
// `dated`: the daily on the date `setup_day` of the date it is given sets the season up, then draws the first round.
enum class SetupPolicy : std::uint8_t { at_construct, season_year_start, dated };
// A dated news item the daily files once (the binding's flag byte 0 -> 1) on that date: kind `kind` to the human manager of the club
// at TOC `club_cell` (the FA Cup's 1999 withdrawal notice).
struct DatedNews {
    std::uint8_t day, month;
    std::int16_t year;
    std::int32_t club_cell;
    std::uint32_t kind;
};
// Clubs another competition holds this season (the club world championship's of the cup's nation, up to `most`): found in the
// competition table by the id at `competition_cell`, read through its vt +0x60, kept out of the divisions and entered last; their
// count in the binding's count byte. In `withdrawal_season`, a single such club withdraws unless the flag byte is `stays`: the
// withdrawn byte is set, the count 0, and the field one short.
struct HeldEntrants {
    std::int32_t competition_cell, defaults_cell;
    std::uint8_t most;
    std::int16_t withdrawal_season;
    std::uint8_t stays;
};

// Which result a failed entry rule's caller sees: the assertion's 0 (or the allocation's -1), or, for the 00/01 rules, the
// entrants released and -1 on a new season (which tests for a negative) else 0.
enum class EntryFailure : std::uint8_t { assertion, release };
// Where calls an authored rule makes return: the listing's call sites, or the routine's exit (as the generator hooks that ran
// the 00/01 rules inside the original's routines: their calls carry those return addresses).
enum class RuleSites : std::uint8_t { listing, exit };

// A stage of the cup besides its own rounds (stage -1): its code and rounds, and stage_calendar's sites it files from: its allocation
// (and that allocation's assertion report) and its first round's date calls.
struct CupStage {
    std::uint16_t code;
    std::span<const CupRound> rounds;
    std::uint8_t allocation_site, first_date_site;
};
// A cup played in two sections and a final (the Auto Windscreens Shield, Binding::sections). Each season's `pool` clubs are collected
// (select_pool, into the object's pool block), sorted (the binding's two orders: the whole pool, then each half), the first half made
// the second section's stage (create_sections, stage 0) and the second half the cup's own entrants (select_entrants); the two
// section winners play the final (create_final, stage 1, when advance_stage reaches `final_stage`).
struct Sections {
    std::uint16_t pool, section;
    // Every club of `levels` in database order; then the first club of level `came_down_to` whose previous division is `came_down_from`.
    std::array<std::uint8_t, 2> levels;
    std::uint8_t came_down_to, came_down_from;
    // The rest, while the nation record's +0x120 bit `ranked_flag` is clear: drawn (COMP_UTIL 0x104635b0) from up to `drawn_pool`
    // clubs of level `came_down_to` (that club excepted), then of the nation's clubs in no level `outside_level` (before the table's
    // reserved clubs; the level's clubs again among them, as the original); with the bit set, the clubs that stayed in level
    // `came_down_to` by their place there, from `first_place` (that place and above first) on.
    std::uint8_t ranked_flag, drawn_pool, outside_level;
    std::int8_t first_place;
    // construct's +0x4b (the second section stage's region) and the CUP_STAGE stack arguments of each stage (+0x38 type, +0x3c
    // extra, +0x44 region; -1: the object's +0x4b).
    std::uint8_t region;
    struct StageArguments {
        std::uint32_t type, extra;
        std::int32_t region;
    } section_stage, final_stage;
    std::int32_t final_at;
    // club_event: a section winner's honour, and the share (0x10476780) of a club out or through: (first, last, steps).
    std::array<std::uint32_t, 3> winner_honour, share;
    // rank_teams: the statistics places from `first_place_after` on, each round's losers `place_step` apart.
    std::uint32_t first_place_after, place_step;
};
struct Rules {
    std::span<const CupRound> rounds;
    std::uint16_t entrants;
    std::span<const EntryRule> entry;
    EntryFailure failure = EntryFailure::assertion;
    RuleSites sites = RuleSites::listing;
    EntrantOrder order{};
    SetupPolicy setup = SetupPolicy::at_construct;
    Day setup_day{};                         // SetupPolicy::dated (day, month; the year the given date's)
    std::uint32_t setup_failure = 0;         // what the daily returns when a set-up step fails
    bool draw_first_round = false;           // the daily draws round 0 (0x1047ef50) once set up
    const DatedNews* news = nullptr;
    const HeldEntrants* held = nullptr;
    std::int16_t finalists_season = 0;       // EntryRule::qualifiers: the finalists enter this season whatever the nation's flag
    std::uint8_t finalists_flag = 0;         // the nation record's +0x120 bit that enters them
    std::uint32_t prize;                              // configure's +0x28
    std::optional<std::uint8_t> bench, substitutes;  // construct's +0x46 / +0x47 (none: the base CUP's)
    // Load policy: a career saved without this cup (a 00/01 career from before the Conference Cup) builds no object: construct
    // returns null when the England builder restores a career and the save held none.
    bool absent_from_old_saves = false;
    // Stage -1's code (stage_calendar) and the cup's other stages (stage 0 on); a cup with sections (Binding::sections).
    std::uint16_t code = 0;
    std::span<const CupStage> stages{};
    const Sections* sections = nullptr;
};

// ---- Binding ------------------------------------------------------------------------------------------------------------

// A byte the cup adds to the base CUP's object: its value on a fresh object (`before_load`: set before the save is read; `fresh`: only
// when the save does not hold the cup), whether new_season clears it, and the save version it is in (newer than `newer_than`, else
// it reads as `old_value`; 0: every version).
struct ExtraByte {
    enum class Init : std::uint8_t { none, before_load, fresh } init;
    std::uint32_t offset;
    std::uint8_t value;
    bool new_season_clears;
    std::uint32_t newer_than;
    std::uint8_t old_value;
};
// What a failed set-up step is: a negative result (the Charity Shield) or zero (the FA Trophy).
enum class SetupTest : std::uint8_t { negative, zero };
inline constexpr std::int64_t leave = INT64_MIN;  // a register the binding does not set
// Where a cup with sections keeps them in the shipped binary: the object's pool block and its size word, the stage region byte; the
// TOC cells of the pool's two qsort descriptors and rank_teams', and of the count of reserved clubs at the club table's end (twice it
// is left out of the random pool); the club's halfword that orders the two section winners; select_pool's frame offset of its drawn
// list; describe_fixture's pool text.
struct SectionsBinding {
    std::uint32_t pool, pool_size, region;
    std::int32_t pool_order, half_order, rank_order, reserved_cell;
    std::uint32_t rating;
    std::uint16_t list, winner_text;
};
struct Binding {
    std::array<std::uint32_t, role_count> entries;
    std::int32_t vtable_slot, pool_slot;
    AssertionText text;  // offsets of the file name, format and title in the pool
    const std::array<RoleSites, role_count>& sites;
    SetupTest setup_test;
    std::array<std::int64_t, 6> start_registers;  // r5..r10 at construct's vt +0x20, as the original's stores leave them
    // r4..r10 as stage_calendar's last format stores leave them at return (the rest: the last date call's), for the listing's sites.
    std::array<std::int64_t, 7> calendar_registers;
    // The TOC cells of the pyramid levels 1..6 and of the competitions entry rules name.
    std::array<std::int32_t, level_count> level_cells;
    std::int32_t fa_cup_cell, fa_trophy_cell = 0;
    std::int32_t random_constants = 0;  // Role::random: the TOC slot of the doubles its copy of Random(n) reads
    // A bit per Role whose assertion chain reloads the format's pool pointer (`lwz r4,pool(r2)`): its last two calls sit 4 and 8
    // bytes later than the usual chain's (the FA Cup's select_entrants: 0x104c4b50, 0x104c4b64).
    std::uint32_t reloaded_format_roles = 0;
    // The cell holding the competition id whose cup object takes the profile's `alternate` rules (the 00/01 Conference Cup), and
    // the cell with the number of competition records it must be below.
    std::int32_t alternate_record_cell, record_count_cell;
    std::uint32_t exit;  // the select_entrants epilogue (RuleSites::exit) and the stage_calendar one
    std::uint32_t calendar_exit;
    // The bytes the cup adds to the base CUP's object, in the order load_extra/save_extra read and write them; `extras_checked`: a
    // short read is the assertion (the League Cup), else results are not tested (the FA Cup).
    std::span<const ExtraByte> extras{};
    bool extras_checked = false;
    // Of those: the byte per_extra counts (and EntryRule::deferred_european / Rules::held count in), the withdrawn byte
    // (CupRound::withdrawn, Rules::held) and the flag byte (Rules::news, HeldEntrants::stays).
    std::uint32_t count_byte = 0, withdrawn_byte = 0, flag_byte = 0;
    // The TOC cell of the comparator descriptor EntrantSort::by_seed_then_tier sorts with (qsort 0x10768300).
    std::int32_t entrant_order_cell = 0;
    // A cup with sections (Rules::sections): construct, destroy, new_season and select_entrants are the sections' (cup_engine_sections.cpp).
    const SectionsBinding* sections = nullptr;
    // stage_calendar's prologue sign-extends the stage into r8 (`extsb r8,r4`), which a stage the cup does not have leaves there.
    bool stage_in_r8 = false;
    // stage_calendar's assertion chain loads the success flag's cell into r4 to clear it (`lwz r4,-0x7bac(r2)`), which stays at
    // return; false where the routine holds the cell in a saved register (the Auto Windscreens Shield's r29).
    bool calendar_flag_in_r4 = true;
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
// The roles of a cup with sections where they differ from the others' (Binding::sections; cup_engine_sections.cpp).
std::uint32_t construct_sections(Cpu&, const Profile&, std::uint32_t object, std::uint32_t year, std::uint32_t record);
std::uint32_t destroy_sections(Cpu&, const Profile&, std::uint32_t object, std::uint32_t deleting);
void new_season_sections(Cpu&, const Profile&, std::uint32_t object);
std::uint32_t select_section(Cpu&, const Profile&, std::uint32_t object);

namespace callee {
inline constexpr std::uint32_t
    cup_construct = 0x10478f20, cup_destroy = 0x10478f70, allocate_object = 0x10773520, free_object = 0x107735a0,
    allocate_block = 0x10775130, free_block = 0x10775170, stats_construct = 0x104533a0, stats_destroy = 0x104536c0,
    stats_reset = 0x104564a0, draw_date = 0x104854f0, fixture_date = 0x10485570, placed_club = 0x10463a90,
    pick_clubs = 0x104635b0, draw_index = 0x10209d10, glue = comp::callee::pointer_glue, allocate_zeroed = 0x10775200,
    read_block = 0x10775fe0, write_block = 0x10776360, sort = 0x10768300, cup_daily = 0x10482ca0, file_version = 0x10775550,
    make_date = 0x107156f0, human_manager = 0x1014c2e0, news_init = 0x102bdf90, news_word = 0x102cb4b0, news_file = 0x102cc140,
    draw_round = 0x1047ef50, reseed = 0x1077b770, stage_construct = 0x104bc3c0, first_round = 0x1047e980, stats_row = 0x10459b50,
    stats_place = 0x10457490, share = 0x10476780, staff_honour = 0x10384500, staff_final_defeat = 0x103846e0,
    staff_final_won = 0x10383410, staff_final_lost = 0x10383b70, fate_text = 0x10450030, stage_fate_text = 0x10464d00,
    format = 0x10727890, set_text = 0x1074b830, append_link = 0x1074bab0;
}
inline constexpr std::uint32_t statistics_size = 0x634, entry_size = 8, round_size = 0x78, club_size = 0x248;
namespace toc {
inline constexpr std::int32_t clubs = -0x7be8, club_count = -0x7b50, records = -0x7bbc, success = -0x7bac;
// The game's state (its word +0x4b2: the current year), which SetupPolicy::season_year_start compares the cup's year with.
inline constexpr std::int32_t game = -0x7a48;
inline constexpr std::uint32_t game_year = 0x4b2;
inline constexpr std::int32_t nation_id = -0x7a10, history = -0x7b48, text = -0x7bb8;  // the cup's nation's id (the held clubs' and the pool's)
inline constexpr std::int32_t file = -0x7b74, managers = -0x7bf0, competitions = -0x7b44, nations = -0x7b98, rng_salt = -0x7b90,
                              rng_start = -0x7b8c, rng_end = -0x7b88, rng_cursor = -0x7b84;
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
    if (p.binding.reloaded_format_roles >> unsigned(role) & 1) {
        const auto& check = p.binding.sites[std::size_t(role)].checks[nth];
        const guest::Assertion a{p.binding.entry(role) + check.at, pool + text.file, pool + text.format, pool + text.title,
                                 frame.at(0) + check.name, frame.at(0) + check.extension, check.line};
        guest::report_assertion(c, a, [&](std::uint32_t target, std::uint32_t back) {
            c.call(target, back + (target == 0x1077b720 ? 4 : target == 0x10769b60 ? 8 : 0));
        });
        return;
    }
    competition_engine::report_check(c, p.binding.sites[std::size_t(role)], p.binding.entry(role), nth,
                                     {pool + text.file, pool + text.format, pool + text.title}, frame.at(0));
}
}

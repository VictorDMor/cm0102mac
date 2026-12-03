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
    std::int8_t weekday;  // passed sign-extended (-1: none, the English December rounds)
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
// `format_round` writes the same fields). Names are CUP.CPP's where it has one. With `sized_by_ties` the entrants,
// ties and field_1e come from the league's tie count (+0xec, a signed byte, read for each): twice, once, twice.
struct RoundFormat {
    std::uint16_t label, index, field_0c, flags, field_10;
    std::uint8_t byte_18;
    std::uint16_t entrants, ties, field_1e, field_20;
    std::uint8_t byte_22, leg_rule, byte_24;
    std::array<std::uint32_t, 3> prizes;
    bool sized_by_ties = false;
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
    tie_break,   // clubs level on points across a zone boundary play it off (Serie A and B)
};
// A playoff stage (a CUP_STAGE object, 0x104bc3c0). `places` are the standings rows (0-based) of its clubs in
// entry order; the same bytes are the stage's seeds (its 0x54 stack argument). `type`, `extra` and `region` are its
// stack arguments +0x38, +0x3c and +0x44 (cup_stage_lifetime.cpp); `code` is the stage's code (stage_calendar).
struct PlayoffStage {
    StagePurpose purpose;
    std::uint16_t code;
    std::span<const KnockoutRound> rounds;
    std::array<std::uint8_t, 8> places;
    std::uint8_t type, extra, region;
    // CUP_STAGE's +0x40 stack argument: -1 the code the stage's calendar wrote in the frame (the Italian series), else this value
    // (the English leagues pass their code as a constant, whatever the calendar call left); and whether the seed bytes' address is
    // its +0x54 argument (the English leagues pass none: 0).
    std::int32_t code_argument = -1;
    bool seeds_argument = true;
    // How many of `places` the stage has; the seed bytes when they are not the places (they sit at `seeds_offset` in the frame);
    // CUP_STAGE's +0x48 argument (1: the draw keeps the seeded pairs); whether the calendar zeroes the stage's round rows before
    // filling them; whether the binding's registers after the stage's calendar apply (false for a format the original never
    // had: the port's expanded First Division playoff).
    std::uint8_t place_count = 4;
    std::span<const std::uint8_t> seed_bytes = {};
    std::uint16_t seeds_offset = 0x5c;
    std::uint32_t draw_argument = 0;
    bool zero_rows = false, binding_registers = true;
};
// Where a byte of the season's promotion places comes from (TableRules::promotion_source).
enum class PromotionField : std::uint8_t { shipped, automatic, playoff_clubs, premier_relegated, conference_promoted, third_relegated };
// The season's format, written by configure (+0x94). Field names from league_base_detail.hpp. The first
// `tie_break_count` tie-break bytes are written; `byte_4c` and `byte_e6` only when not -1.
struct TableRules {
    std::uint16_t legs;   // +0x3c: how often each pair meets (inferred)
    std::uint8_t type;    // +0x42
    std::uint8_t win_points, draw_points, byte_c6;
    std::array<std::uint8_t, 4> tie_breaks;  // +0xc7..+0xca (league_base::table::tie_break)
    std::uint8_t tie_break_count;
    std::uint8_t automatic_promotion, playoff_clubs, byte_c2, relegation;
    std::uint8_t bench, substitutions;       // +0x46, +0x47
    std::uint16_t flags;                     // or-ed into +0xdc
    std::int16_t byte_4c = -1, byte_e6 = -1;  // +0x4c, +0xe6 (inferred: +0xe6 arms the tie check, daily_update)
    bool clears_a8_de = true;  // configure zeroes the halfwords +0xa8 and +0xde (the Italian series; the English leagues leave them)
    // The season's promotion places the registry decides (season_competition_rules.hpp, EnglandRules::promotion resolved for the
    // league's season, as english_rules::new_season reads it): the field that replaces each of +0xc0..+0xc3 (shipped: the value
    // above stays).
    std::array<PromotionField, 4> promotion_source{};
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
// What result_points does with kind 0 (a playoff stage's places): Serie C moves all three on by one (and maps kind 1's places 1-2 to
// `promoted`); the English leagues add `offset` to places `first`..`last` and leave kind 1 alone.
enum class PlayoffMarks : std::uint8_t { serie_c, offset };
struct ResultMarks {
    std::array<Band, 2> bands;
    std::array<std::uint8_t, 2> promoted;
    PlayoffMarks playoff = PlayoffMarks::serie_c;
    std::uint8_t first = 0, last = 0, offset = 0;
};
// collect_clubs' prize news when it depends on the game's date (the English leagues): the year of the date at TOC -0x7b80 above
// `after_year` files `later`, else `earlier` (0x1049f6d0 with the amount and no record).
// One prize news call: the amount and the record it is filed for (`own` the league's, a TOC cell of a division id, or none), and
// the r6 the original leaves at the call (0: the caller's).
struct PrizeNews {
    enum class Record : std::uint8_t { none, own, cell };
    std::uint32_t amount;
    Record record = Record::none;
    std::int32_t cell = 0;
    std::uint32_t r6 = 0;
};
struct DatedPrizeNews {
    std::uint16_t after_year;
    std::span<const PrizeNews> later, earlier;
};
struct Rules;
// A season format the league keeps by its stored bytes rather than by the season's rules: the bytes +0xc0 and +0xc1 that
// configure wrote (a season configured with the withdrawn `expanded` preset keeps them in the save) select `rules` for the
// roles that run after configure (the stage calendar, the playoff stages, result_points). Matched on the bytes alone, whatever
// the build or the presets (as english_rules::expanded_season).
struct StoredFormat {
    std::uint8_t automatic, playoff_clubs;
    const Rules* rules;
};
// A part of a calendar whose rounds the original files from its own call sites: the first round_date (0x104a9810) and match_slot
// (0x104a9890) site of the part in the routine's listing order.
struct CalendarPart {
    std::span<const LeagueRound> rounds;
    std::uint16_t first_round, date_site, slot_site;
};
// A calendar whose December rounds depend on the season (the English leagues): Rules::calendar is the opening part; then the day of
// round `pivot` counted from 1 December of the season's year (DATE's 0x107156f0 with day 1, month 11) selects `variants[d - first]`,
// any other value the assertion report and `fallback`; then `closing`. Every variant has the same rounds.
struct DecemberRounds {
    std::uint16_t pivot;
    std::int16_t first;
    std::array<CalendarPart, 7> variants;
    CalendarPart fallback, closing;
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
// How the league's playoff stages live.
enum class PlayoffFormat : std::uint8_t {
    // Serie C: the stages array is made with the league (one per Rules stage); each season deletes the stage objects
    // and keeps the array; the stages are the fixed places' promotion playoff and playout.
    fixed_places,
    // Serie A and B: no stage until a daily update finds clubs level on points across a zone boundary; then one
    // tie-break stage (TieBreaks). Each season frees the array (the objects stay: a quirk of the original) and
    // re-arms the check (+0x49 1); the tie count is saved with the league (+0xec, load/save_extra).
    tie_breaks,
    // The Premier League: no stage at all (count 0, no array); destroy and new_season leave the stage fields alone.
    none,
};
// What club_event records of a playoff stage's outcome (stage != -1).
enum class PlayoffEvents : std::uint8_t {
    // Serie C: by the stage's purpose; the beaten finalist's staff get a share (0x10476780) and the defeat (0x103846e0).
    serie_c,
    // The English leagues, whatever the stage: a winner (1) is promoted (share 50), its row marked 0 and the byte at r7 set to 1; a
    // club through a round (0) gets the honour `playoff_honour` and the walk goes on; a beaten club (-1, 2) is marked 0xfe.
    english,
};
// The tie-break play-offs (Serie A and B). The zone of each place is a byte: rows i and i+1 level on points (+0x1c)
// in different zones play off. `zones` is the shipped table (the module's TOC data, read there while it is this);
// with `european` the zones are refilled from the nation's European places (UEFA_SEEDING 0x104b7e30: the Champions
// League places 2, the UEFA Cup places 3, two Intertoto places 4) and the relegation places (5, from `last_place`
// down).
struct TieBreaks {
    std::span<const std::uint8_t> zones;
    bool european;
    std::uint8_t last_place;
    bool first_tie_only;       // daily_update: the first tie found is sorted and the check stops (Serie A)
    bool resort_on_result;     // club_event: the table is sorted before a tie-break winner moves up (Serie A)
    bool settle_without_ties;  // the playoff with no tie left calls vt +0x9c (Serie A)
};
// A season driver's pyramid (Serie A runs the Italian divisions' rollover). Levels are indices into
// Binding::pyramid's cells. An optional level (Serie C2: present when its first division has an object) switches
// the branches marked `optional`.
struct Exchange {  // 0x104a9210 between two levels: the upper's and the lower's objects, then r6, 1, r8, r9
    std::uint8_t upper, lower;
    std::uint32_t r6, r8, r9;
    bool mode_r7 = false;  // r7 is link_divisions' mode (its r4) rather than 1 (the English leagues)
};
// A new_season limit call (0x104aa240) on one level with its own arguments; `optional` levels are null-tested first.
struct LevelLimit {
    std::uint8_t level;
    std::uint32_t value, excluded, included, minimum;
    bool optional = false;
};
// How a season driver exchanges clubs with the levels around its played ones.
enum class PyramidExchange : std::uint8_t {
    // Serie A: the unplayed level's best clubs ranked up, the lowest divisions' relegated down (exchange_with_unplayed), and the
    // regroupings.
    unplayed_ranked,
    // The Premier League: with the Conference in the game, link_divisions' Third-Conference exchange behind a ground test, and the
    // feeder leagues' champions into the Conference (rank_pass_2); without it, the Conference's best club up to the Third Division
    // behind the ground test and the Third's relegated down (rank_pass_1). A season whose stored bytes give more than one place each
    // way (the Third's +0xc3, the Conference's +0xc0) runs the port's several-places exchange instead (english_rules::several_places).
    english_conference,
};
// The exchange with a level the game does not play: the clubs of `sources` (with `same_nation`: also their
// nation's +0x68 the Binding's nation cell) are ranked (COMP_UTIL 0x104635b0) and the best `promoted` join
// `target`; the clubs marked relegated (row +0x40 = 3) of the `lowest` divisions (rows counted by the first) go to
// `relegated_to`.
struct UnplayedExchange {
    std::array<std::uint8_t, 3> sources;
    std::uint8_t source_count;
    bool same_nation;
    std::uint8_t target, promoted;
    std::array<std::uint8_t, 3> lowest;
    std::uint8_t lowest_count, relegated_to;
};
// The regional regrouping of a level: its clubs (at most `per_group` times the groups) are sorted (the qsort
// descriptor of the Binding) and dealt `per_group` to each group in order; with `news`, a club that changes group
// files the news item 0x13.
struct Regroup {
    std::array<std::uint8_t, 3> groups;
    std::uint8_t group_count, per_group;
    bool news;
};
struct LimitArguments {  // 0x104aa240's r4-r7
    std::uint32_t value, excluded, included, minimum;
};
struct Pyramid {
    std::uint8_t optional_level;
    std::span<const std::uint8_t> prepared, prepared_optional;  // link_divisions: their vt +0xac, in order
    std::span<const Exchange> exchanges, exchanges_optional;
    UnplayedExchange unplayed, unplayed_optional;  // rank_pass_1 (no optional level), rank_pass_2
    Regroup groups, groups_optional;               // news_report, sort_pass
    std::span<const std::uint8_t> limited, limited_optional;  // new_season: 0x104aa240 on these (the second replaces)
    LimitArguments limit;
    std::span<const std::uint8_t> seasons, seasons_optional;  // new_season: their vt +0x10 (the second adds)
    PyramidExchange exchange = PyramidExchange::unplayed_ranked;
    // Per-level limits (replace `limited`/`limit` when set) and whether the driver's vt +0x64 comes before the limits and the lower
    // seasons (the Premier League) rather than after them (Serie A).
    std::span<const LevelLimit> level_limits = {};
    bool refresh_before_seasons = false;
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
    PlayoffFormat playoff_format = PlayoffFormat::fixed_places;
    const TieBreaks* ties = nullptr;
    // collect_clubs: the season's prize pool (0x1049f540, its result at +0x28) and the prize news amount
    // (0x1049f6d0); 0: none.
    std::uint32_t prize_pool = 0, prize_news = 0;
    const Pyramid* pyramid = nullptr;
    // The prize news by the game's date (replaces prize_news when set).
    const DatedPrizeNews* dated_news = nullptr;
    // The table's December rounds (DecemberRounds; calendar is then its opening part).
    const DecemberRounds* december = nullptr;
    PlayoffEvents playoff_events = PlayoffEvents::serie_c;
    // The staff honour (0x10384500) values of a table outcome 1 (club_event, stage -1) and of a playoff club through a round.
    std::array<std::uint16_t, 3> table_honour{0xa0, 0x82, 0x28}, playoff_honour{};
    // create_playoff_stages' clubs block: four words (the Italian series) or one per playoff club (the table's +0xc1, the English).
    bool clubs_per_playoff_club = false;
    // The Premier League's named reserves (EnglandRules::premier_named_reserves, english_rules::named_reserves: a career's bench
    // override wins) after configure's bytes.
    bool premier_named_reserves = false;
    // construct's stage count (+0x2c) and stages array: -1 one per `stages`; 0 none (the Conference: its knockout calendar is there,
    // stage 0 of the calendar, but no stage is ever made).
    std::int8_t stage_count = -1;
    // The table's match slots: as listed (TV kickoff slots), or one unscheduled slot per round at its first slot's site (the
    // Conference of the 2000/01 data).
    bool tv_kickoff_slots = true;
    const StoredFormat* stored = nullptr;
    // construct's halfwords +0xe2 and +0xe4 (the ground a club needs to come up, inferred: the Premier League's exchange with the
    // Conference tests a club's ground against the Third Division's); 0 and 0: not written.
    std::uint16_t ground_capacity = 0, ground_seats = 0;
};

// What every Rules must satisfy for the roles to run (checked at compile time for the checked-in profiles; an
// authored-pack compiler must check it too). The preset fixtures file the same number of matches on each date; a
// tie-break league has its tie rules and one tie-break stage; the tie-break count fits.
constexpr bool valid(const Rules& rules) {
    const auto& presets = rules.presets;
    if (presets.dates.empty() != presets.pairings.empty()) return false;
    if (!presets.dates.empty() &&
        (presets.pairings.size() < presets.dates.size() || presets.pairings.size() % presets.dates.size() != 0))
        return false;
    if (rules.table.tie_break_count > rules.table.tie_breaks.size()) return false;
    if (rules.playoff_format == PlayoffFormat::tie_breaks &&
        (!rules.ties || rules.ties->zones.empty() || rules.stages.size() != 1 ||
         rules.stages[0].purpose != StagePurpose::tie_break))
        return false;
    if (rules.playoff_format == PlayoffFormat::fixed_places)
        for (const auto& stage : rules.stages)
            if (stage.purpose == StagePurpose::tie_break) return false;
    return rules.clubs > 0;
}

// ---- Binding -----------------------------------------------------------------------------------------------------

enum class Role : std::uint8_t {
    construct, destroy, new_season, advance_stage, create_playoff_stages, stage_calendar, club_event,
    describe_fixture, result_points, configure, prepare_moves, collect_clubs, preset_fixtures,
    daily_update, load_extra, save_extra, link_divisions, rank_pass_1, rank_pass_2, news_report, sort_pass, sort_clubs,
};
inline constexpr std::size_t role_count = std::size_t(Role::sort_clubs) + 1;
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
// The original's call sites of one role (league_engine_italy_sites.inc, from the listing): each `bl` with the
// offset of its return address from the routine's entry, sorted by target then address; and its assertion reports
// (the offset of the `bl 0x10739890`, or of the assert 0x107755c0's `bl`, the frame offsets of the two buffers and
// the source line) in listing order.
struct Site {
    std::uint32_t target;
    std::uint16_t back;
};
struct Check {
    std::uint16_t at, name, extension, line;
};
struct RoleSites {
    std::span<const Site> calls;
    std::span<const Check> checks;
    std::uint16_t frame;  // the routine's frame size (`stwu`): the assertion buffers and stack arguments sit in it
};
// The original's r4 and r5 at a tie-break league's configure call in construct (its register allocation).
enum class ConstructRegisters : std::uint8_t { fixed_stages, one_zero, zero };
// The frame of a tie-break routine: its zone table and tie list are guest stack the routine reads back (a mutated
// club count reads past them into the saved registers), so the routine keeps the original's frame image: its size,
// the first saved register, and the offsets of the zone table, the two seeding outputs (European places at +1, UEFA
// at +0), the tie list and the stage calendar's two outputs (count, code).
struct TieFrame {
    std::uint16_t size;
    std::uint8_t first_gpr;
    std::uint16_t zones, seeding, list, count, code;
};
// r4-r9 as the original's stores of a playoff stage's last round format leave them (stage_calendar), per stage:
// a value, `natural` (the last callee's), or `twice_ties` (the tie count doubled, as the sized format stores it).
inline constexpr std::int64_t natural = -1, twice_ties = -2;
inline constexpr std::int64_t start_vtable = -1, start_caller = -2;
using StageRegisters = std::array<std::int64_t, 6>;
// What a register holds at the calls of an exchange with an unplayed level, in its three phases (collecting the
// level's clubs, promoting the best, relegating): a callee below the promotions reads leftover stack that holds
// these registers (a saved-register image), so the exchange keeps the original's r19-r31 there (and its frame
// image). `cell` is the TOC word at `slot`; `caller` leaves the caller's value.
enum class Held : std::uint8_t { caller, object, lowest_0, lowest_1, lowest_2, list, found, cursor, rows, index, promoted, row, cell };
struct HeldRegister {
    Held collect, promote, relegate;
    std::int32_t slot = 0;
};
struct PassRegisters {
    std::uint16_t frame;
    std::array<HeldRegister, 13> held;  // r19..r31
};
// The TOC cells of a season driver's levels (Pyramid's indices), the cell its same-nation filter compares with, the
// qsort descriptor its regroupings sort with, and the registers of its two exchanges (rank_pass_1, rank_pass_2).
// The frame and r26-r31 of a regrouping: the news item it files is a frame buffer whose unwritten bytes are what
// its earlier callees saved there (the original's registers), so it keeps the original's frame image, buffers and
// registers at its calls. `record`, `index` and `cursor` are the deal's (the caller's before it).
enum class GroupHeld : std::uint8_t { caller, record, index, cursor, group_0, group_1, group_2, found, cell };
struct RegroupRegisters {
    std::uint16_t frame;
    std::uint8_t first_gpr;
    std::uint16_t list, item;
    std::array<GroupHeld, 6> held;  // r26..r31
    std::int32_t slot;              // the TOC word a `cell` register holds
    // r7-r10 at the qsort (they reach it): the records' base, the club count's cell, and the collect loop's leftovers.
    enum class Left : std::uint8_t { records, club_count, found, index, club };
    std::array<Left, 4> sort;
};
struct PyramidBinding {
    std::span<const std::int32_t> levels;
    std::int32_t nation, regroup_order;
    PassRegisters unplayed, unplayed_optional;
    RegroupRegisters groups, groups_optional;
};
struct Binding {
    std::array<std::uint32_t, role_count> entries;  // 0: the profile has no routine of its own for the role
    std::int32_t vtable_slot, pool_slot;
    std::int32_t division_slot;  // the cell of the division's id (collect_clubs)
    Link parent, next;
    std::int32_t champion_cup_slot;  // the cell of the champion's cup id; 0: none
    // Whether the clone's configure holds the two links in r8 and r9 and 4 in r10 at its calendar call (they reach
    // the virtual call as arguments); C1B's keeps the caller's there.
    bool configure_link_registers;
    // The TOC data (r2 + offset, two halfwords) the playoff routine copies as the first stage's seed bytes: the shipped
    // first stage's places. Read there (it is guest memory) while the season's first stage has the shipped places.
    std::int32_t first_seeds;
    // The order the last playoff stage frees its two blocks: the clubs then the schedule, except C1B's (the schedule
    // first). It is the allocator's order of releases, so later allocations can see it.
    bool schedule_freed_first;
    PoolText text;
    std::span<const PooledName> names;
    std::array<RoleSites, role_count> sites;
    std::span<const StageRegisters> stage_registers;
    // Whether the calendar's prologue sign-extends the stage into r8 (`extsb r8,r4`: Serie C), which a stage the
    // league does not have leaves there.
    bool stage_in_r8 = false;
    // Tie-break leagues: the TOC cells of the zone tables daily_update and the playoff copy, and of the seeding object.
    std::int32_t zones_daily = 0, zones_playoff = 0, seeding = 0;
    TieFrame daily_frame{}, playoff_frame{};
    // r6-r10 at daily_update's call of the base class's day (which reads them): what the original's copy of the zone
    // table left there: 0-3 its k-th word, 4 its halfword +0x10, 5 the table's address, -1 the caller's.
    std::array<std::int8_t, 5> daily_zone_registers{-1, -1, -1, -1, -1};
    // A tie-break league's club_event keeps its arguments in non-volatile registers (and saves r13-r31: its frame
    // image) where the base class's outcome routine it calls finds them in leftover stack: the register of each
    // argument (0: none).
    struct EventRegisters {
        std::uint8_t object, club, event, fixture;
    } event_registers{};
    // r4-r10 at the tie result's final virtual calls (their targets read them), by the path the move took: the
    // winner swapped with the row above, moved with the row below, or no move. The sources are the original's
    // register allocation: `row_byte`/`row_half` read the moved row before the swap at `offset`.
    enum class Left : std::uint8_t {
        natural, count_offset, count, one, event, fixture, standings, row_offset, row_byte, row_half,
    };
    struct EventLeft {
        Left swap, below, none;
        std::uint8_t offset = 0;
    };
    std::array<EventLeft, 7> event_left{};
    ConstructRegisters construct_registers = ConstructRegisters::fixed_stages;
    const PyramidBinding* pyramid = nullptr;
    // r13-r31 at those calls, by path (their callees save them, and a callee below reads leftover stack): `held` the
    // argument registers above (or the caller's), `index` the winner's row, `offset` its byte offset, `row` its
    // address, the moved row's fields (`byte`/`half` sign-extended/`word`, before the swap), the club count.
    enum class Kept : std::uint8_t { held, index, index_less_1, offset, row, minus_1, byte, half, word, count };
    struct KeptRegister {
        Kept kind = Kept::held;
        std::uint8_t offset = 0;
    };
    struct EventPaths {
        std::array<KeptRegister, 19> swap, below, none;  // r13..r31
    };
    const EventPaths* event_kept = nullptr;
    // r4-r10 at the tie routines' "no tie" vt +0x9c (its target reads r7-r10): the tie loop's leftovers. `index` is the
    // loop's index at its end, `*_before` of the row before it; `equal_or_uefa` the last row level on points with the
    // next, else the European refill's UEFA count less 8; `refill` that count less 8, else the Champions League's.
    enum class Loop : std::uint8_t {
        natural, zero, zones, standings, standings_or_zones, index, offset, offset_before, row_before, points_before,
        equal_or_uefa, refill,
    };
    std::array<Loop, 7> daily_left{}, playoff_left{};
    // The pyramid's first lower season call has the competition table in r4 (its load), the others the last callee's.
    bool season_r4_table = false;
    // construct's competition byte +0x4a (0x11 the Italian series, 9 the English leagues: inferred, the ruling body's kind).
    std::uint8_t ruling_body = 0x11;
    // r5-r7 at construct's start-up call (vt +0x20): `start_vtable` the vtable word it stored, `start_caller` the caller's, else
    // the value (ENG_THIRD's ground halfwords are still there).
    std::array<std::int64_t, 3> start_registers{start_vtable, start_caller, start_caller};
    // destroy frees the stages array only when set and clears the field (the English leagues; the Italian series free it whatever
    // it holds and leave the field).
    bool stages_cleared = false;
    // r10 at configure's calendar call where configure_link_registers.
    std::uint32_t configure_r10 = 4;
    // create_playoff_stages ends by setting the last stage index to the last stage made (the Italian series; the English leave it
    // to advance_stage, which set it before the call).
    bool playoffs_set_last_stage = true;
    // construct writes the ground halfwords after the start-up call (the Conference) rather than before it (the Third).
    bool ground_after_start = false;
    // configure's r8-r10 at its calendar call: the next level's id cell itself in r8, 0 in r9 and configure_r10 (the Premier
    // League), instead of configure_link_registers' ids.
    bool configure_next_cell = false;
    // configure writes the bench and substitution bytes (+0x46/+0x47: the Premier League writes neither).
    bool configure_bench = true;
    // The lower seasons' first `season_r4_levels` calls have the competition table in r4 (with season_r4_table).
    std::uint8_t season_r4_levels = 1;
    // link_divisions' r4 and r5 at its first call: this level's id times four and the competition table (the Premier League: the
    // Third Division's); -1 the caller's.
    std::int8_t link_r4_level = -1;
    // r5 at construct's configure call (+0x94): `start_caller` what the calls before left, else a value (the Conference's ground seats).
    std::int64_t configure_call_r5 = start_caller;
    // result_points leaves r4 = the kind sign-extended (the Italian series) or what the statistics lookup left (the English).
    bool result_r4_kind = true;
    // describe_fixture's register allocation: what r29-r31 hold while its callees run, the registers its two stack bytes are
    // loaded into (the form +0x3f, the byte +0x3b), and whether the text path loads the pool into r10 (fidelity: 0x1074bab0 copies
    // the callees' register save area).
    enum class DescribeHeld : std::uint8_t { output, buffer, clubs };
    struct DescribeRegisters {
        std::array<DescribeHeld, 3> held{DescribeHeld::output, DescribeHeld::buffer, DescribeHeld::clubs};
        std::uint8_t form_register = 11, byte_register = 12;
        bool pool_in_r10 = true;
    } describe_registers{};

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
// The Rules of the season's playoff phase: the stored format's where the league's bytes match it (StoredFormat), else season_rules.
const Rules& stored_rules(Cpu&, const Profile&, std::uint32_t league);
// The whole rule set the registry resolves for that season (its other competitions' fields as the edition has them).
CompetitionRules season_rule_set(Cpu&, const Profile&, std::uint32_t league);
// The parts of the roles a policy adds (league_engine_ties.cpp, league_engine_pyramid.cpp).
struct Calls;
void create_tie_break_stage(Cpu&, const Profile&, std::uint32_t league);
std::uint32_t tie_break_event(Cpu&, const Profile&, std::uint32_t league, std::uint32_t club, std::int8_t event,
                              std::int8_t stage, std::uint32_t fixture);
// A season driver's new season before its own (vt +0xb8 at glue site `glue`, the exchanges, the regroupings) and
// after its set-up (the limits, the lower levels' seasons from glue site `glue`, which it moves past their sites).
void begin_pyramid_season(Cpu&, const Profile&, std::uint32_t league, const Calls&, std::size_t glue);
void end_pyramid_season(Cpu&, const Profile&, std::uint32_t league, const Calls&, std::size_t& glue);
// The guest address of a pool name the binding lists (a logic error for a name it does not).
std::uint32_t pooled_name(Cpu&, const Profile&, std::string_view name);
// The return address of the original's `nth` `bl target` in `role` (listing order; past the last, the last: an
// authored rule can make more calls than the shipped code). A logic error for a target the role never calls.
std::uint32_t back(const Profile&, Role, std::uint32_t target, std::size_t nth = 0);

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
        // The link register in the caller's save word, as the original's prologue (`stw r0,8(r1)`): the same value,
        // and the production proof's sign that the C++ ran before a still-generated callee (league_engine_checks.cpp).
        c.put32(caller_ + 8, lr_);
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

// The role's frame, the size of the original's (Binding::sites).
inline StackFrame role_frame(Cpu& c, const Profile& p, Role role) {
    return StackFrame(c, p.binding.sites[std::size_t(role)].frame);
}
// The original's assertion report `nth` of `role` (its site, its buffers in this frame, its line), with the
// module's pool. It clears the success flag.
inline void report(Cpu& c, const Profile& p, std::uint32_t frame_base, Role role, std::size_t nth) {
    const auto& check = p.binding.sites[std::size_t(role)].checks[nth];
    const auto pool = c.toc(p.binding.pool_slot);
    const auto& text = p.binding.text;
    guest::report_assertion(c, {p.binding.entry(role) + check.at, pool + text.file, pool + text.format, pool + text.title,
                                frame_base + check.name, frame_base + check.extension, check.line});
}
inline void report(Cpu& c, const Profile& p, const StackFrame& frame, Role role, std::size_t nth) {
    report(c, p, frame.at(0), role, nth);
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
                              preset_constructor = -0x5ff0,  // the preset fixture row's constructor (0x108baeec)
                              date = -0x7b80;        // the game's date (day-of-year halfword, then the year halfword)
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
    stage_construct = 0x104bc3c0, advance_round = 0x1047ef50, fate_text = 0x10450030, interpolated_share = 0x10476780,
    glue = 0x10781320,              // a virtual call (comp::virtual_call)
    prize_total = 0x1049f540, prize_news = 0x1049f6d0, record_place = 0x104a47f0, base_daily = 0x104a1540,
    read_file = 0x10775fe0, write_file = 0x10776360,   // fread, fwrite
    seeding = 0x104b7e30,           // UEFA_SEEDING: a nation's European places (two bytes out)
    head_to_head = 0x1049f030, qsort = 0x10768300, standing = 0x1049ea00,
    move_in = 0x1049f780, move_out = 0x1049f8e0,  // (driver, club, record, 1): a club into / out of a division (inferred)
    rank_clubs = 0x104635b0,        // COMP_UTIL: (clubs, count, wanted): the best `wanted` first (inferred)
    exchange = 0x104a9210, limit_club_byte = 0x104aa240,
    make_date = 0x107156f0,         // DATE.CPP: (date out, day, month, year, r7) the date's record (its day-of-year halfword at +0)
    news_enabled = 0x102cdbf0, news_start = 0x102bdf90, news_field = 0x102cb4b0, news_file = 0x102cc140;
}
// A role's calls at the original's sites: the `nth` `bl target` of the role (Binding::sites).
struct Calls {
    Cpu& c;
    const Profile& p;
    Role role;
    std::uint32_t at(std::uint32_t target, std::size_t nth = 0) const { return back(p, role, target, nth); }
    std::uint32_t operator()(std::uint32_t target, std::size_t nth, std::initializer_list<std::uint32_t> arguments = {}) const {
        return call(c, target, at(target, nth), arguments);
    }
    // The `nth` call through the pointer glue: the virtual `slot` of the first argument's object.
    std::uint32_t virtual_call(std::uint32_t slot, std::size_t nth, std::initializer_list<std::uint32_t> arguments) const {
        return comp::virtual_call(c, slot, at(callee::glue, nth), arguments);
    }
};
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

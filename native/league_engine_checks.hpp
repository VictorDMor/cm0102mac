#pragma once
// The the Italian series checker's case lists. A block adds a `league_engine_checks_<block>.cpp`
// with LEAGUE_ENGINE_CASES blocks; the checker runs each case's call as the original and as
// the C++ in forked children from a real state (a career with --world), then the same call with
// mutated inputs (values the original actually read), and compares all the game can observe.
// Pointers and states come from the real game, never fabricated.
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cm::aot::league_engine_checks {
inline constexpr std::uint32_t module_start = 0x105413d0, module_end = 0x10569fdc;
// The English leagues' span (ENG_SECOND.CPP, ENG_THIRD.CPP).
inline constexpr std::uint32_t english_start = 0x1052c9d0, english_end = 0x10531c70;
// ENG_CONF.CPP, ENG_FIRST.CPP and ENG_PRM.CPP.
inline constexpr std::uint32_t english_lower_start = 0x10524600, english_lower_end = 0x1052c9d0;
inline constexpr bool family_code(std::uint32_t address) {
    return (address >= module_start && address < module_end) || (address >= english_start && address < english_end) ||
           (address >= english_lower_start && address < english_lower_end);
}
// The routines of the families (tools/league_engine_audit.py ALL_ROUTINES): 95 Italian, 48 English.
inline constexpr std::size_t module_routines = 143;
// A mapped area outside the game's memory for rows a case builds (stage rows, a scratch file's buffers, handles).
inline constexpr std::uint32_t scratch_base = 0x60000000, scratch_size = 0x400000;
struct Write { unsigned size; std::uint32_t address, value; };
struct Case {
    std::uint32_t entry = 0;
    std::vector<std::pair<unsigned, std::uint32_t>> registers;  // r3...
    std::vector<Write> memory;                                  // applied to both sides, undone afterwards
    std::optional<double> f1;
    std::string label = {};
    // Another module's routines answered on both sides (entry, r3) when dispatched, with no
    // body run: for paths that depend on what the snapshot can't produce. An entry listed several times
    // answers its successive calls in the order listed (the last repeats).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> answers = {};
    // Memory written on both sides each time a routine the checked one calls is dispatched, before
    // it runs (or is answered): for outcomes that need a record to change in the middle of a call,
    // which no starting state produces. The comparison is of the two bodies from that same event.
    // The routine must reach the dispatcher on both sides (not a routine under check, a leaf run in
    // place or a tactics owner); with --call-trace a poke that fires on one side more than on the
    // other is a finding, and the ones that fire on neither are counted (pokes_unfired).
    struct Poke { std::uint32_t entry; std::vector<Write> writes; };
    std::vector<Poke> pokes = {};
    // The run ends as the game's exit would (ApplicationExit, what the original does at 0x1076f7d0) when `entry` is dispatched for the nth time (1-based), on
    // both sides: for a loop the original never leaves (the game driver). The case's expectation (`verify`) runs on the state at that moment, and the comparison
    // is of the memory written up to it (and the imports seen), not of the registers.
    std::vector<std::pair<std::uint32_t, unsigned>> exits = {};
    // An expectation checked on the final state of both runs (not of the mutated ones): false is a failure of the whole check. For what
    // the two runs can agree on and still get wrong (the bytes of a file against an independent serialization, a round trip).
    std::function<bool(State&)> verify = nullptr;
    // Start with FPSCR cleared (the snapshot's has the sticky inexact bit set, which hides a missing inexact result).
    bool clear_fpscr = false;
    // When nonzero, each answered call of the pointer-call glue 0x10781320 writes r12 (the descriptor the caller loaded from the object's vtable) at glue_log + 4 * the
    // call's ordinal, on both sides: the answer carries no r12 otherwise, so a call through the wrong vtable slot would be invisible.
    std::uint32_t glue_log = 0;
    // Entries of this unit the case answers although the checker checks them: allowed only for a routine both sides reach through
    // the dispatcher (the game driver's cases answer 0x1011c330, which the C++ driver calls with c.call and the original's page in
    // place, declining to the dispatcher): the answer then applies to both sides alike.
    std::vector<std::uint32_t> answered_checked = {};
    // An answer for one call only: the `nth` dispatch (from 1) of `entry` in a run is answered with `answer` and the others run. For a
    // failure at a later call of the same routine (the second allocation of a constructor). Like `answers`, it reaches only calls both
    // sides make through the dispatcher.
    struct NthAnswer { std::uint32_t entry; unsigned nth; std::uint32_t answer; };
    std::vector<NthAnswer> nth_answers = {};
    // Runs in each compared child (and in the child that finds the reads to mutate) before the routine under test, on both sides alike: brings the
    // world to a state the career does not hold by running original routines (original_call below): the season's set-up, a stage advanced. It restores
    // the registers it was given; its memory effects stay. Sees the case's `memory` writes.
    std::function<void(State&)> setup = nullptr;
};
// For Case::setup: runs the original body of `entry` with r3... = arguments from the current state, restores the registers and returns r3.
std::uint32_t original_call(State& s, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments);
// The leagues, in the audit's order (tools/league_engine_audit.py MODULES, then ENGLISH_MODULES).
enum Series : unsigned { serie_a, serie_b, serie_c1a, serie_c1b, serie_c2a, serie_c2b, serie_c2c, english_second, english_third, english_first, english_conference,
               english_premier, series_count };
inline constexpr const char* series_name[series_count] = {"A", "B", "C1A", "C1B", "C2A", "C2B", "C2C", "ENG2", "ENG3", "ENG1", "CONF", "PRM"};
inline constexpr bool english(Series series) { return series >= english_second; }
// The roles (tools/league_engine_audit.py ROLE) and the table that places each of the 95 entries (league_engine_checks_roles.inc,
// generated by `league_engine_audit.py --roles`).
enum class Role { construct, destroy, new_season, daily_update, load_extra, save_extra, advance_stage, stage_calendar, club_event,
                  describe_fixture, result_points, configure, prepare_moves, link_divisions, collect_clubs, preset_fixtures,
                  create_playoff_stages, rank_pass_1, rank_pass_2, news_report, sort_pass, sort_clubs };
// The entry of a series' routine in a role, 0 where the series has none (the base class's routine runs there).
std::uint32_t entry_of(Series series, Role role);
// The league_engine_checks_roles.inc rows: where an entry lies and what it is.
struct RoleRow { Series series; Role role; std::uint32_t entry, end; };
const std::vector<RoleRow>& role_rows();
// The TOC slot of each series' competition-id word (SETUP's counters; collect_clubs compares the clubs' division with it).
inline constexpr std::int32_t id_slot[series_count] = {-0x7488, -0x675c, -0x6760, -0x6764, -0x6768, -0x676c, -0x6770, -0x67a8, -0x67ac, -0x67a4, -0x6874, -0x67a0};
inline const char* role_name(Role role) {
    constexpr const char* names[] = {"construct", "destroy", "new_season", "daily_update", "load_extra", "save_extra", "advance_stage",
                                     "stage_calendar", "club_event", "describe_fixture", "result_points", "configure", "prepare_moves",
                                     "link_divisions", "collect_clubs", "preset_fixtures", "create_playoff_stages", "rank_pass_1",
                                     "rank_pass_2", "news_report", "sort_pass", "sort_clubs"};
    return names[unsigned(role)];
}
// The league objects the checker works on, per series. The 26-country career has live objects for A, B, C1A and C1B; the others are
// built before the cases by the original constructor on a fresh allocation (`built`), in the competition table's free slot of their id.
struct SeriesObject {
    std::uint32_t object = 0;    // the league object (0: none could be made)
    std::uint32_t record = 0;    // its 0x6c-byte competition record
    std::uint32_t id = 0;        // the competition id (the record's +0)
    bool built = false;          // made by the checker (the career has none)
    unsigned clubs = 0;          // club count (+0x3e)
    int stages = -1;             // last stage index (+0x30)
};
struct World {
    SeriesObject series[series_count];
    std::uint32_t vtable[series_count] = {0x108db064, 0x108db120, 0x108db1dc, 0x108db298, 0x108db354, 0x108db410, 0x108db4cc,
                                          0x108da87c, 0x108da954, 0x108da6cc, 0x108da5f4, 0x108da7a4};
    std::uint32_t ctor[series_count] = {0x105413d0, 0x10548240, 0x1054eeb0, 0x105545f0, 0x10559d50, 0x1055f380, 0x105649b0,
                                        0x1052c9d0, 0x1052f300, 0x105267c0, 0x10524600, 0x10529840};
    std::uint32_t year = 0;      // the season's year the live objects hold
    std::uint32_t objects_size(Series which) const { return which <= serie_b ? 0xf0 : 0xec; }
};
// The world the case lists see (set before them, in the checker's main).
const World& world();
// The case lists' helper: adds a case for `series` in `role` (skipped where the series has no routine in that role), labelled
// "<role> <series> <detail>". The object is the series' league object (0 if none could be made: skipped).
struct Emit {
    std::vector<Case>* cases;
    unsigned added = 0;
    std::uint32_t object(Series series) const { return world().series[series].object; }
    void add(Series series, Role role, Case item, const std::string& detail) {
        const auto entry = entry_of(series, role);
        if (!entry || !object(series)) return;
        item.entry = entry;
        item.label = std::string(role_name(role)) + " " + series_name[series] + (detail.empty() ? "" : " ") + detail;
        cases->push_back(std::move(item));
        ++added;
    }
};
// Builds the series the career lacks (the original constructors on fresh allocations) and fills the world; league_engine_checks_world.cpp.
void prepare_world(State& s);
struct Scenario {
    State& s;
    std::uint32_t r32(std::uint32_t at) const { return std::uint32_t(s.memory.read<4>(at)); }
    std::uint32_t u16(std::uint32_t at) const { return std::uint32_t(s.memory.read<2>(at)); }
    std::uint32_t u8(std::uint32_t at) const { return std::uint32_t(s.memory.read<1>(at)); }
    std::uint32_t toc(int slot) const { return r32(0x108bba90 + std::uint32_t(slot)); }
    std::uint32_t global(int slot) const { return r32(toc(slot)); }
    // The world's records: club (0x248) and competition (0x6c) tables, and the people
    // (0x70 each, `people()` of them; database_init_detail.hpp's person).
    std::uint32_t club(unsigned index) const { return global(-0x7be8) + index * 0x248; }
    std::uint32_t competition(unsigned index) const { return global(-0x7bbc) + index * 0x6c; }
    std::uint32_t person(unsigned index) const { return global(-0x7be0) + index * 0x70; }
    std::uint32_t people() const { return global(-0x7be4); }
    // The stack pointer a case starts from (a frame's locals sit at fixed addresses below it).
    std::uint32_t sp() const { return std::uint32_t(s.r<4>(guest::reg::gpr(1))); }
    const SeriesObject& series(Series which) const { return world().series[which]; }
};
// Writes for a case's memory, and a label's hex.
inline Write w8(std::uint32_t at, std::uint32_t value) { return {1, at, value & 0xff}; }
inline Write w16(std::uint32_t at, std::uint32_t value) { return {2, at, value & 0xffff}; }
inline Write w32(std::uint32_t at, std::uint32_t value) { return {4, at, value}; }
inline void append(std::vector<Write>& to, const std::vector<Write>& more) { to.insert(to.end(), more.begin(), more.end()); }
inline std::string hex(std::uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "%x", value);
    return text;
}
using CaseList = std::function<void(const Scenario&, std::vector<Case>&)>;
struct CaseBlock {
    CaseBlock(const char* name, CaseList list);
};
#define LEAGUE_ENGINE_CASES_JOIN2(a, b) a##b
#define LEAGUE_ENGINE_CASES_JOIN(a, b) LEAGUE_ENGINE_CASES_JOIN2(a, b)
// LEAGUE_ENGINE_CASES("ratings") { if (!scenario.match) cases.push_back({.entry = 0x..., .registers = {{3, ...}}}); }
#define LEAGUE_ENGINE_CASES(name) \
    static void LEAGUE_ENGINE_CASES_JOIN(league_engine_cases_, __LINE__)(const ::cm::aot::league_engine_checks::Scenario&, std::vector<::cm::aot::league_engine_checks::Case>&); \
    static ::cm::aot::league_engine_checks::CaseBlock LEAGUE_ENGINE_CASES_JOIN(league_engine_block_, __LINE__){name, LEAGUE_ENGINE_CASES_JOIN(league_engine_cases_, __LINE__)}; \
    static void LEAGUE_ENGINE_CASES_JOIN(league_engine_cases_, __LINE__)([[maybe_unused]] const ::cm::aot::league_engine_checks::Scenario& scenario, [[maybe_unused]] std::vector<::cm::aot::league_engine_checks::Case>& cases)
}

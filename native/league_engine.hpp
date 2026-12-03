#pragma once
// The league engine: one implementation of the league roles that the original repeats per competition module, each
// role parameterized by a profile (league_engine_detail.hpp: Binding, the ties to the shipped binary, and Rules, the
// football, resolved per season through season_competition_rules.hpp). The first family is the Italian series
// (ITA_SER_*.CPP, tools/league_engine_audit.py); the adapter (league_engine_adapter.hpp) is the guest ABI edge and
// league_engine_routines*.inc list the entries and the profile each one runs with.
//
// Every role is native inside: typed arguments, native locals, direct calls to the rewritten LEAGUE.CPP, CUP.CPP,
// CUP_STAGE.CPP, COMP.CPP and COMP_UTIL.CPP routines. Still called through the dispatcher (generated, or C++ with
// only a guest ABI): COMP_STATS 0x104533a0/0x104536c0/0x104564a0/0x10459b50, STAFF_RECORDS 0x10381b70/0x103822e0/
// 0x10382e50/0x10384500/0x103846e0, OFFICIALS_MANAGER 0x102d46c0, the text object 0x1074b830/0x1074bab0, the
// localized format 0x10727890, the allocator (0x10773520 new, 0x107735a0 delete, 0x10775130 new[], 0x10775170
// delete[]), the array helpers (0x107735f0, 0x10773150, 0x10773610), the assert 0x107755c0, the assertion report's
// calls and the virtual destructor of a stage (glue 0x10781320).
#include "guest_abi.hpp"

namespace cm::aot::league_engine {
using guest::Cpu;
struct Profile;
namespace italy {
// The seven Italian series (league_engine_italy.cpp).
extern const Profile serie_a, serie_b, serie_c1a, serie_c1b, serie_c2a, serie_c2b, serie_c2c;
}
namespace england {
// The English leagues (league_engine_england.cpp): ENG_PRM.CPP, ENG_FIRST.CPP, ENG_SECOND.CPP, ENG_THIRD.CPP and ENG_CONF.CPP.
extern const Profile premier_league, first_division, second_division, third_division, conference;
}

// The constructor (called by SETUP 0x103526a0): the league object with `year` (a halfword) and the competition
// record. Builds the first season unless the league is read from the save. Returns the object.
std::uint32_t construct(Cpu&, const Profile&, std::uint32_t league, std::uint32_t year, std::uint32_t record);
// Virtual +0x08. `deleting` is the r4 word: its low halfword, signed, above 0 frees the object. Returns the object.
std::uint32_t destroy(Cpu&, const Profile&, std::uint32_t league, std::uint32_t deleting);
// Virtual +0x10: the next season (the year moves on, the table, schedule and stages are rebuilt).
void new_season(Cpu&, const Profile&, std::uint32_t league);
// Virtual +0x30: the league table is over; the first call builds the playoff stages.
void advance_stage(Cpu&, const Profile&, std::uint32_t league);
// The playoff stages (cup_stage objects) from the final table, and the champion's cup place.
void create_playoff_stages(Cpu&, const Profile&, std::uint32_t league);
// Virtual +0x44: the schedule of stage `stage` (-1 the league table itself): a new[] array of rounds, 0 for a stage
// the league does not have. Writes the round count and the stage's code (halfwords) and, when `enabled_out` is not
// null, whether the stage is the table (a byte).
std::uint32_t stage_calendar(Cpu&, const Profile&, std::uint32_t league, std::int8_t stage, std::uint32_t count_out,
                             std::uint32_t code_out, std::uint32_t enabled_out);
// Virtual +0x4c: what the league records of a club's outcome `event` in stage `stage` (-1 the table): the staff
// records and the standings row's mark. `output` is r7 (the English leagues set its byte for a promoted club), `fixture`
// the deciding match (r8). Returns 0.
std::uint32_t club_event(Cpu&, const Profile&, std::uint32_t league, std::uint32_t club, std::int8_t event,
                         std::int8_t stage, std::uint32_t output, std::uint32_t fixture);
// Virtual +0x50: a club's fate text into `output`. `club` is the club's index. The playoff outcomes have the league's
// own wording; the rest is COMP.CPP's 0x10450030 with `mode` (r8), `pass` (r9) and the caller's stack bytes.
// `kind` and `stage` are the raw r5 and r6 words (COMP.CPP's text takes r5 whole).
void describe_fixture(Cpu&, const Profile&, std::uint32_t league, std::uint32_t club, std::uint32_t kind, std::uint32_t stage,
                      std::uint32_t mode, std::uint32_t pass, std::uint8_t stack_byte, std::uint8_t form, std::uint32_t output);
// Virtual +0x70: the three bytes of `club`'s statistics row (+0x76..+0x78), remapped for the playoff zones.
void result_points(Cpu&, const Profile&, std::uint32_t league, std::uint32_t club, std::int8_t kind, std::uint32_t first,
                   std::uint32_t second, std::uint32_t third);
// Virtual +0x1c: the base class's day (0x104a1540: `day` r4 and `flag` r5 pass through), then in a tie-break league
// the check for clubs level on points across a zone boundary (TieBreaks): their order settled, and a tie-break stage
// started (+0x2c 1, vt +0x30), or the check disarmed (vt +0x9c). Returns the base's result.
std::uint32_t daily_update(Cpu&, const Profile&, std::uint32_t league, std::uint32_t day, std::uint32_t flag);
// Virtual +0x28 / +0x2c: the league's own byte of the save (the tie count +0xec). Load returns 1.
std::uint32_t load_extra(Cpu&, const Profile&, std::uint32_t league, std::uint32_t file);
void save_extra(Cpu&, const Profile&, std::uint32_t league, std::uint32_t file);
// Virtual +0xb8 of a season driver (Serie A): every level's move places (vt +0xac) and the exchanges between levels.
// `mode` (r4) is the r7 of the exchanges whose Exchange says so (the English leagues); the Italian ones pass 1.
void link_divisions(Cpu&, const Profile&, std::uint32_t league, std::uint32_t mode = 1);
// A season driver's exchange with a level the game does not play (Pyramid::unplayed, or with `optional_level`
// present Pyramid::unplayed_optional: ITA_SER_A's 0x10543c10 and 0x10543e70).
void exchange_with_unplayed(Cpu&, const Profile&, std::uint32_t league, bool optional_level);
// A season driver's regional regrouping (Pyramid::groups with news, 0x10544430; Pyramid::groups_optional, 0x105445a0).
void regroup(Cpu&, const Profile&, std::uint32_t league, bool optional_level);
// The clubs level on `points` (a halfword): head-to-head first (0x1049f030), then sorted (qsort with the league's
// order 2) and every row's slot byte renumbered.
void sort_tied_clubs(Cpu&, const Profile&, std::uint32_t league, std::uint32_t points);
// Virtual +0x94: the season's format (places, points, links) and its schedule. Returns 1.
std::uint32_t configure(Cpu&, const Profile&, std::uint32_t league);
// Virtual +0xac: the clubs' final places before the moves between divisions.
void prepare_moves(Cpu&, const Profile&, std::uint32_t league);
// The standings rows for the division's clubs: 1 when the division has the rules' number of clubs.
std::uint32_t collect_clubs(Cpu&, const Profile&, std::uint32_t league);
// The first season's fixture list by club name (+0xe8); dropped when a name is not found.
void preset_fixtures(Cpu&, const Profile&, std::uint32_t league);
}

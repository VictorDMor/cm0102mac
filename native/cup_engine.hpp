#pragma once
// The cup engine: the roles of a domestic cup object (CUP.CPP's kind: rounds +0xa0, entrants +0xa4, matches +0xac) as typed C++,
// one function per role, run with a cup's profile (cup_engine_detail.hpp: its Binding to the shipped binary and its Rules). The
// English cups' design is .local/rewrites/eng_cups/design.md; the machinery it shares with the league engine is
// competition_engine_common.hpp. Drafts: cup_engine_routines.inc lists them for the check tools only.
#include "guest_abi.hpp"
#include <cstddef>
#include <cstdint>

namespace cm::aot::cup_engine {
using guest::Cpu;

// The roles a cup routine plays (vtable slot or caller in the comment).
enum class Role : std::uint8_t {
    construct,        // SETUP's England builder 0x103510d0
    destroy,          // +0x08
    new_season,       // +0x10
    stage_calendar,   // +0x44
    configure,        // +0x94
    select_entrants,  // direct: construct and new_season, or the daily set-up
    daily_update,     // +0x1c
    load_extra,       // +0x28
    save_extra,       // +0x2c
    random,           // direct: the FA Cup's copy of the game's Random(n), from select_entrants' scaled draws
    news_action,      // NEWS.CPP's action (the FA Cup's 1999 withdrawal item): opens the dialog
    dialog_draw,      // the dialog's draw handler
    dialog_answer,    // the dialog's answer handler
    // A cup with sections (the Auto Windscreens Shield, Binding::sections): its stage roles, as the league engine's playoff stages'.
    advance_stage,        // +0x30
    record_final_places,  // +0x38
    club_event,           // +0x4c
    describe_fixture,     // +0x50
    rank_teams,           // +0x64
    result_points,        // +0x70
    select_pool,          // direct: construct and new_season (the two sections' clubs)
    create_sections,      // direct: construct and new_season (the second section's stage)
    create_final,         // direct: advance_stage (the final's stage)
};
inline constexpr std::size_t role_count = 22;
const char* role_name(Role);

struct Profile;

// (object, year, record): the object built (the base CUP's constructor, the cup's fields, its season set up unless the save holds
// it), or null where a load policy refuses it.
std::uint32_t construct(Cpu&, const Profile&, std::uint32_t object, std::uint32_t year, std::uint32_t record);
std::uint32_t destroy(Cpu&, const Profile&, std::uint32_t object, std::uint32_t deleting);
void new_season(Cpu&, const Profile&, std::uint32_t object);
// (object, stage, out count halfword, out code halfword, out enabled byte or null): the rounds block of stage -1, else 0.
std::uint32_t stage_calendar(Cpu&, const Profile&, std::uint32_t object, std::int8_t stage, std::uint32_t count_out,
                             std::uint32_t code_out, std::uint32_t enabled_out);
std::uint32_t configure(Cpu&, const Profile&, std::uint32_t object);
// The entrant rows (+0xa4) by the season's entry rules: 1 when complete, 0 or -1 as the rules' failures say. `rollover` is true
// when new_season asks (the caller's return address), which some failure policies return -1 for.
std::uint32_t select_entrants(Cpu&, const Profile&, std::uint32_t object, bool rollover);
// (object, date, phase byte): a cup set up on its season year's first morning (SetupPolicy::season_year_start) does so, then the
// base CUP's daily (0x10482ca0), whose result it returns; 0 when a set-up step fails.
std::uint32_t daily_update(Cpu&, const Profile&, std::uint32_t object, std::uint32_t date, std::uint32_t phase);
// (object, file): the bytes the cup adds to the base CUP's record (Binding::extra), read (1 when read whole, else 0 after the
// assertion) or written (the write's result).
std::uint32_t load_extra(Cpu&, const Profile&, std::uint32_t object, std::uint32_t file);
std::uint32_t save_extra(Cpu&, const Profile&, std::uint32_t object, std::uint32_t file);
// The FA Cup's: Random(n) (the game's pooled draw, as COMP_UTIL 0x10463000 with this module's constants), and its screen tier.
std::int32_t random(Cpu&, const Profile&, std::int32_t bound);
void news_action(Cpu&, const Profile&, std::uint32_t first, std::uint32_t second);
void dialog_draw(Cpu&, const Profile&, std::uint32_t dialog);
std::uint32_t dialog_answer(Cpu&, const Profile&, std::uint32_t button);

// A cup with sections (Binding::sections): the clubs of both sections (+0xb4, 1 when complete, else 0), the stage of the second
// section from them, the final's stage from the two section winners; +0x30 moves the cup to its next stage (the final at the
// rules' stage, shared with the league engine); +0x38 the final's places (the final stage's vt +0x38); +0x4c a club's outcome in the
// staff records; +0x50 a club's fate text (the stack bytes as league_engine::describe_fixture's); +0x64 the statistics' places of
// both sections; +0x70 the three bytes of a club's statistics row.
std::uint32_t select_pool(Cpu&, const Profile&, std::uint32_t object);
void create_sections(Cpu&, const Profile&, std::uint32_t object);
void create_final(Cpu&, const Profile&, std::uint32_t object);
void advance_stage(Cpu&, const Profile&, std::uint32_t object);
void record_final_places(Cpu&, const Profile&, std::uint32_t object);
std::uint32_t club_event(Cpu&, const Profile&, std::uint32_t object, std::uint32_t club, std::int8_t event, std::int8_t stage,
                         std::uint32_t fixture, std::uint32_t r9);
void describe_fixture(Cpu&, const Profile&, std::uint32_t object, std::uint32_t club, std::uint32_t kind, std::uint32_t stage,
                      std::uint32_t mode, std::uint32_t pass, std::uint8_t stack_byte, std::uint8_t form, std::uint32_t output);
void rank_teams(Cpu&, const Profile&, std::uint32_t object);
void result_points(Cpu&, const Profile&, std::uint32_t object, std::uint32_t club, std::int8_t kind, std::uint32_t first,
                   std::uint32_t second, std::uint32_t third);

namespace england {
// ENG_CHARITY.CPP and ENG_FA_TROPHY.CPP (whose class also runs the 00/01 Conference Cup: its rules, by the object's record);
// ENG_CC_CUP.CPP (the League Cup); ENG_FA_CUP.CPP (the FA Cup).
// ENG_AUTO_CUP.CPP (the Auto Windscreens Shield: two sections and a final).
extern const Profile charity, fa_trophy, league_cup, fa_cup, auto_cup;
}
}

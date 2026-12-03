// The Italian series ITA_SER_*.CPP (tools/league_engine_audit.py): entry, end, results, digest of the original body, hook.
// LEAGUE_ENGINE_ROUTINE runs in production; LEAGUE_ENGINE_DRAFT only in the check tools. Entries not listed run generated.
// A hook reads the guest ABI's arguments, calls the league engine with the entry's profile and sets r3:
//   LEAGUE_ENGINE_ROUTINE(0x105417c0, 0x10542b00, R3, "digest", [](Cpu& c) { league_engine::stage_calendar(c, italy::serie_a, ...); })
// (`italy::` and the role functions are declared in league_engine.hpp; the adapter has `using namespace league_engine`.)
// 0x10548210, the callback the seven preset_fixtures hand to 0x104aab30 (descriptor 0x108baeec), belongs to none of the 95 and is never listed.
// Each block appends the #include of its league_engine_routines_<block>.inc below.
#include "league_engine_routines_serie_c.inc"
#include "league_engine_routines_serie_ab.inc"
#include "league_engine_routines_england.inc"
#include "league_engine_routines_england_first_conference.inc"
#include "league_engine_routines_england_premier.inc"

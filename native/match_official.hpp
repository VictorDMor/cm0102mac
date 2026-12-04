#pragma once
// MATCH_OFFICIAL.CPP (tools/match_official_audit.py): the referee object a match carries at match + 0xe030,
// {match, competition, strictness: a halfword at +8}, built by the match set-up (MATCH_ENG 0x101d1730 and
// 0x101d25a4), consulted by the contact code (foul or advantage) and destroyed with the match.
// Native-first (CLAUDE.md, 2026-11-06): native locals, one frame at each entry, the guest ABI at the edge. The three
// match_discipline owners (0x1021bec0, 0x10221e00, 0x10223100) are not in this header.
// Dependencies still generated, called through the dispatcher: the generator's refill 0x1077b770 and the delete 0x107735a0.
#include "guest_abi.hpp"
#include <array>

namespace cm::aot::match_official {
using guest::Cpu;
inline constexpr std::array<std::uint32_t, 7> entries{0x1021b010, 0x1021b020, 0x1021b2a0, 0x1021b820, 0x1021b860, 0x1021c260, 0x10222290};

// 0x1021b010: clears the referee's two words (match, competition). Frameless; leaves r0 = 0 (no reader).
void clear(Cpu&, std::uint32_t referee);
// 0x1021b020: stores the match and the competition and sets the strictness: 5000 with no competition; else up to five draws
// (bounds 350, 300, 250, 200, 150) each compared with the competition's reputation (halfword +0x16), the first below it
// choosing 7750, 7250, 6750, 6250 or 5750; none: 5250. Leaves no result.
void construct(Cpu&, std::uint32_t referee, std::uint32_t match, std::uint32_t competition);
// 0x1021b2a0: the unit's copy of the pooled Random(bound) (instruction for instruction COMP_UTIL 0x10463000 with its
// doubles at TOC -0x5264), also for bounds of 0x10000 and more in magnitude. Leaves only r3 (callers read r3).
std::int32_t random(Cpu&, std::int32_t bound);
// 0x1021b820: deletes the referee (0x107735a0) when it is not null and `flag` (a signed halfword) is above 0; returns it.
std::uint32_t destroy(Cpu&, std::uint32_t referee, std::int16_t flag);
// 0x1021b860: the foul or advantage decision for a contact by `actor` of kind `contact` (a signed halfword; 0x25 is the
// special kind). Returns whether a foul is given; then `*kind_out` = 4 and `*severity_out` = 1 + a draw below the actor's
// byte +0x14. May lower (-250, no foul) or raise (+175) the strictness. Draws from the pool (RNG order as the original).
bool foul_decision(Cpu&, std::uint32_t referee, std::uint32_t actor, std::int16_t contact, std::uint32_t kind_out,
                   std::uint32_t severity_out);
// 0x10222290: the offside call. `side` (a signed byte: 0 or 1) is the attacking side, `line` and `position` signed bytes (the call
// concerns a position beyond `line`, and the side's own offside line at match + 0x7925 / 0x7926 must not be behind it), `passer`
// a player of the match or null. Returns the first player of the side's rows (twenty, in their order) that the offside line
// catches (a pointer), or 0; on the way the referee's strictness falls (-0x4b, -0x19, -0xf) or rises (+0xf). Draws from the pool
// in the original's order; a reported assertion (the match pointer making the rows start at 0) ends the game as the original does.
// Leaves only r3.
std::uint32_t offside_call(Cpu&, std::uint32_t referee, std::uint32_t side, std::uint32_t line, std::uint32_t position,
                           std::uint32_t passer);
// 0x1021c260: the foul judgement for a contact by `actor` against `target` of kind `contact` (a signed byte; 19, 33, 34, 1, 12, 21, 35,
// 36, 41..50, 56, 95..97 have bodies, every other value the default ending). `passed` is the fifth argument (contact 19 looks at it).
// Writes `*hurt_out` (the contact hurt the target), `*harm_out` (severity; cleared first) and, when a foul is given, `*kind_out`. Returns 0, 1,
// or 7 (cases 12 and 43). May change the referee's strictness (-250, +25, +175, -150). Draws from the pool in the original's order.
// Leaves only r3.
std::uint32_t foul_judgement(Cpu&, std::uint32_t referee, std::uint32_t actor, std::uint32_t target, std::uint32_t contact,
                             std::uint32_t passed, std::uint32_t kind_out, std::uint32_t harm_out, std::uint32_t hurt_out);
}

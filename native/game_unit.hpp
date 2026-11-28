#pragma once
// GAME.CPP (tools/game_unit_audit.py): the application's game object. Each block of the module declares its routines in its
// own section below, with the original's entry; a routine takes the `Cpu` where the original leaves registers a caller can
// read (game_unit_routines*.inc lines call it with the guest ABI's arguments and set r3). game_unit_detail.hpp names the
// records and globals the routines read.
//
// Dependencies still generated, called through the dispatcher (c.call): the match engine's watched-day advance 0x101ccdb0
// (its own adapter runs it; the call site's return address is how it knows who called).
#include "guest_abi.hpp"

namespace cm::aot::game_unit {
using guest::Cpu;

// Block `leaves` (game_unit_leaves.cpp): small queries, two qsort comparators and two thin callbacks.
// 0x1013aca0: value + change as a signed halfword, held between `minimum` and `maximum` (below the minimum the minimum wins,
// otherwise the smaller of the sum and the maximum, so a minimum above the maximum still returns the minimum for a small sum).
// All four arguments are the low bytes of their registers, signed; the result is the sum's low byte (a sum outside the byte
// range can only come out when the maximum lies outside it). Leaves r4 (the clamped value as a halfword) as the original does.
std::int8_t add_clamped(Cpu&, std::int8_t value, std::int8_t change, std::int8_t minimum, std::int8_t maximum);
// 0x1013acf0: qsort comparator of an array of signed halfwords (the sort passes the elements' addresses): first minus second.
// Leaves r4 (the second element) as the original does.
std::int32_t compare_halfwords(Cpu&, std::uint32_t first, std::uint32_t second);
// 0x1013ad10: qsort comparator of an array of record pointers (the sort passes the slots' addresses): the signed halfword at
// +4 ascending, then the one at +6. Leaves r4 (the second record) and r5 (the first) as the original does.
std::int32_t compare_records_by_pair(Cpu&, std::uint32_t first_slot, std::uint32_t second_slot);
// 0x1013ad50: whether `day` (a signed halfword) equals the word at `source` modulo 365 (remainder of the truncating division,
// so negative for a negative word), or that remainder plus 120, or plus 240 (each taken modulo 365 again, truncating). Leaves
// r4 (the sign bit of the last division's correction when the first test hits, else `day`), r5, r6, r7 (the three remainders)
// and r8 (the word) as the original does; its caller 0x1011c330 reads r7-r10 afterwards.
bool day_in_three_part_cycle(Cpu&, std::int16_t day, std::uint32_t source);
// 0x1013ae10: whether the signed halfword `value` is 0, 80, 173 or 250.
bool is_marker_value(Cpu&, std::int16_t value);
// 0x10131dd0: a descriptor target (the game driver registers it, 0x10119530): with a fixture queue (the word the TOC
// -0x7420 cell holds) it advances the watched matches, 0x101ccdb0(queue, 0). Returns r3: the queue-cell's address when the
// queue is null (the original returns what it loaded), else the callee's result.
std::uint32_t advance_watched_fixtures(Cpu&);
// 0x1013ef40: the first person in the 50 slots at +0x98 of `table` (a null slot or `person` itself is skipped) whom `person`
// dislikes (0x100d9580); 0 when `person` has no preferences record (+0x18) or none qualifies. Leaves r4 and the registers
// the dislike query leaves as the original does.
std::uint32_t first_disliked_in_slots(Cpu&, std::uint32_t table, std::uint32_t person);
}

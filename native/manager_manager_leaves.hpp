#pragma once
// MANAGER_MANAGER.CPP leaves block, written native-first: twelve small routines that call little
// or nothing of the module (the board's departure reason, the news posts of a manager's change, three
// text pickers, a few row accessors and the three virtual stubs). Values live in native locals; the
// guest ABI appears at the entries and at the calls to code outside the block. The module's club
// table is `object` (TOC -0x79f0): the object's word at +0 points to a row of 0x4c bytes per club id.
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// 0x101a9e00: the board's reason to part with the manager of club number `club_index`, as a code (0: none),
// for the review (0x101a8ad0 files it in the departure record). In the order the original tests them:
//   - a club with a 0x100c7d00 flag answers 0;
//   - more than two of the club's 50 person slots (+0x98) with a deal (0x10082f90) marked 0x10000000: 9;
//   - when 0x100d9440 holds for the club: a league whose results record (0x10459b50) shows more than 25 games
//     (byte +4) and more than one point (+0x58), whose virtual test (+0xa4 through 0x10781320) passes, answers 0xb
//     when the record's byte +0x76 reaches the league's limit (halfword +0x3e less byte +0xc3) and the league's
//     byte of 0x10462870 (sp+0x3a) stays under it; the row's budget double (+0x30) under its limit (+0x38) with
//     the row's halfword +0x12 under -300: 0xa;
//   - the row (0x4c bytes per club in the table at *object): +0x12 under -750 (the kind byte of 0x10197f00 not
//     1) and a draw that is a multiple of 3: 2; with 0x100d9440, flag 0x10 at +2: 7; +0x10 under -350: 3; +0x14
//     under -750: 5; two draws modulo the halfwords +0xa and +6 (0 draws nothing), the first under the second: 8;
//     +0x16 under -750 and a draw that is no multiple of 3: 4; the club's manager (+0x90) with the days
//     since his dates (+0x4c, +0x50; 0x10718130) above a draw modulo 2000 plus 1000: 6.
// The draws are the module's table, in that order (a wrap calls 0x1077b770). Halfwords are sign-extended; a
// draw modulo a halfword never takes the original's floating-point split (|n| < 0x10000). r3 = the code.
std::uint32_t departure_reason(guest::Cpu& c, std::uint32_t object, std::uint32_t club_index);
// 0x101b2a30: files the news (kind 0x1777) of the outcome of a club's manager with the news desk (not before the
// event date of TOC -0x7a9c is past today's, and only for a club with a manager at +0x90): the manager's id and
// three name ids, the club's id, the owner's three name ids and id (-1 each without an owner), a code 0..4 from the
// row's counters +8, +0xa, +0xc lying more than 500 under the row's +6 (each with a draw: a multiple of 3 gives
// 2, 1, or, for the third, 3 or 4 by a second draw modulo 5), `flag` (a byte), a draw modulo 10 (1 for a manager
// whose staff record's level, 0x100d2f50, is above 10), and puts it on the desk by the manager's id (the last 16
// people: 0x102cc8e0), the club's reputation (above 5000: 0x102cc400) or its league (not the home league:
// 0x102cc280). Stamps today's date into the row at +0x18. Draws are the module's table, in that order.
void post_outcome_news(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flag);
// 0x101b1720: files the news (kind 0x1776) about a person with a club to the news desk, once for each recipient
// 0x103fc710 lists for him (up to 30 words in the frame), when a first draw modulo 4 is not 0 and the event date
// of TOC -0x7a9c is not past today's: his id, three name ids, status byte, club id, the word at `count_at`, a second
// draw modulo 4.
void post_move_reach_news(guest::Cpu& c, std::uint32_t person, std::uint32_t count_at);
// 0x101b7830: files the news (kind 0x1772) of a club's manager's tenure: the club's id and the days since the
// manager's start date at +0x4c/+0x4e (365 to the year; 100 without a manager) with the desk. Stops when
// the event date of TOC -0x7a9c is past today's.
void post_tenure_news(guest::Cpu& c, std::uint32_t club);
// 0x101b8e80: files the news (kind 0x1782) of a club's manager's names and id with the desk. Stops when the
// event date of TOC -0x7a9c is past today's. Reads the club's manager at +0x90 without a test.
void post_manager_names_news(guest::Cpu& c, std::uint32_t club);
// 0x101b0020: whether the club has a manager flag (0x100d3c40) and no 0x100c7d00 flag, its row's halfword
// at +8 is under 3000 and the employer record (0x10103510) holds a negative 64-bit counter. r3 = 0 or 1.
bool club_in_the_red(guest::Cpu& c, std::uint32_t object, std::uint32_t club);
// 0x101b0f30: sets the club's row halfwords +6, +8, +0xc and +0xa (in that order) to the low halfword of `value`.
void set_row_ratings(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t value);
// 0x101bb900: a text of the kind byte `kind` (1..6, six pool texts) into `out`, when `out` is not null and the
// halfword `limit` is at least 15 (0x10727890 puts the pool text in `out`).
void pick_request_text(guest::Cpu& c, std::uint32_t kind, std::uint32_t out, std::uint32_t limit);
// 0x101bdf00: the same with kinds 1 and 2 (two pool texts).
void pick_pair_text(guest::Cpu& c, std::uint32_t kind, std::uint32_t out, std::uint32_t limit);
// 0x101b6ff0, 0x101b75c0, 0x101b8af0: three words of the COMP.CPP class's vtable (TOC -0x619c, see
// tools/test_comp_audit.py) that other units' classes share: `li r3,0; blr`, reached through a function pointer
// only (no direct caller in the export). A virtual method that answers false. r3 = 0.
void virtual_stub_false(guest::Cpu& c);
}

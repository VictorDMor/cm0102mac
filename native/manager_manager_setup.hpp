#pragma once
// MANAGER_MANAGER.CPP setup block, written native-first: the manager-world object (SETUP.CPP's new-game and load
// paths build it, 0x10193630; the screens that leave a game free it, 0x10193a20) and its save file. The object has
// six words: the table of club rows (0x4c bytes each, one per club) at +0, and five lists the rematch, board and
// news blocks keep at +4 (8-byte entries), +8 (0x28-byte offers), +0xc (0x10), +0x10 (4) and +0x14 (0x20-byte
// entries). Values live in native locals; the guest ABI appears at the entries and at the calls to code outside
// the block.
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// 0x10193630: builds the object `object` in place. Five empty lists (0x10773520 + 0x10738c00, in the order +8, +4,
// +0xc, +0x10, +0x14), then: with `file` null, the club rows (a block of club count * 0x4c, assertion 0x69 and the
// game's exit when the allocation fails) and the start-of-game state of every club (0x10194dc0); with a save file,
// the load (0x10193b10) and, when it fails, the lists and rows released, rebuilt and started afresh as for a new
// game (assertion 0x9f). Before it all the game's data file is looked up by a name made of two interleaved texts
// (FSMakeFSSpec, 0x1077fee0), with a dialog and a retry until it exists. r3 = the object.
std::uint32_t create_club_object(guest::Cpu& c, std::uint32_t object, std::uint32_t file);
// 0x10193a20: releases the object's rows (0x10775170) and its five lists (0x10738c20, deleting them), setting each
// member to 0 (a null object does nothing); the object itself is deleted (0x107735a0) when the halfword `flag`
// is positive. r3 = the object.
std::uint32_t destroy_club_object(guest::Cpu& c, std::uint32_t object, std::uint32_t flag);
// 0x10193b10: reads the object's save data from `file` (0x107475b0, 0x10747a80): the row count and the rows (old
// saves, version 0x3e040 and earlier, have 0x44-byte rows that are widened to 0x4c, a date from 0x107156f0 filling
// the new field), then the five lists, each a count and that many fixed-size entries added with 0x10738d10. Lists
// four and five exist from version 0x3e034 on (the last one's entries are 0x20 bytes from 0x3e035); older files' 0x18-byte entries of the last list are
// widened to 0x20 bytes in the frame (padding bytes as the frame held them). The file is closed on every path.
// r3 = 1 when everything was read, 0 on a missing file, a short read or a failed allocation.
bool load_club_object(guest::Cpu& c, std::uint32_t object, std::uint32_t file);
// 0x10194380: writes the object to `file` (the same layout): the club count word, the rows, then each list's count
// and entries. Every failure (null file, failed open, a short write, an empty club table, a count mismatch, a
// list shorter than its count) files the game's assertion (lines 0x21a..0x2b2), clears the success flag and ends,
// closing the file when it is open.
void save_club_object(guest::Cpu& c, std::uint32_t object, std::uint32_t file);
// 0x10194dc0: the start-of-game state of the object's club rows. First the people (the 0x70-byte table): a person
// with a club (+0x20) and status 5 or 0xc becomes that club's manager (+0x90) and is left as is; status 0xb is left
// alone; 0xd and 0xf become 0xb when the person has a post (+0x14) and 8 (no club) without; any other status loses
// the club; then, with no other club (+0x24) and no previous status (+0x62), the status is kept as the previous one,
// and any status but 0xb is cleared. Then each club: one the human flag (0x100c7d00) marks needs a region with a
// league table to take part; a club 0x100ce250 accepts has its reputation capped by the region's and its manager
// and slots cleared; the row's dates, strength and counters are reset. A club with a pending question (0x100c96e0)
// gets four ratings drawn around its reputation (the module's draw table, single-precision arithmetic as the original
// does it) and is filed with 0x101b5b20; any other gets the ratings 5000 and, when it has a manager (0x100d3c40) or
// is a club of a league whose region asks for it, 0x101b5b20 and then the rematch plan 0x101aaa90.
void start_club_rows(guest::Cpu& c, std::uint32_t object);
}

#pragma once
// MANAGER_MANAGER.CPP move block, written native-first: a manager leaving or taking a post and what the club's
// board row does about it (0x101b5b20 and the routines around it). Values live in native locals; the guest ABI
// appears at the entries and at the calls to code outside the block. Each routine keeps the original's frame
// (size and saved registers); the 8-byte records the original builds in its frame are copied whole into the
// object's list, so the frame bytes they cover are the original's.
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// 0x101b5b20: recomputes the club's row after its manager's post ends (or a new one is looked for): the row's
// level (+0x2c) and flag set (+0xe) from the league's rules, the club's standing and its rivals, the three
// ratings pulled up, the manager's own ratings (staff record +0x2a/+0x2c) moved toward the club's reputation and
// the row's counters cleared. `announce` is a byte: set, the new flag set goes to the news desk (0x101b7000 for a
// human club, 0x101b75d0 otherwise). A human club takes the level from its region's table instead (0x102b7450).
// Chances (the module's draw table) file a record {1, 6, club} in the object's list at +4 for a long-serving
// manager. Ends at once, without the ratings part, for a club whose league rules have no base level.
void retire_post(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t announce);
// 0x101b7000: files the message of kind 0x177e (the club, its flag set `flags` as a signed halfword, `level`) with
// the news desk (0x102cc030).
void post_row_news(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flags, std::uint32_t level);
// 0x101b75d0: files the message of kind 0x1771 (the club, its flag set as a signed halfword) with the news desk
// (0x102cc140) unless the event date is past today's.
void post_flags_news(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flags);
// 0x1019dd00: gives a club that has just lost its manager a new board row: 0x101b5b20 (announcing), then the
// ratings re-rolled by draws around the reputation and the manager's staff ratings, the counters cleared,
// 0x10382890 for the deals, and for a manager of the last 16 people the tactics and the applicants' links.
void renew_club_row(guest::Cpu& c, std::uint32_t object, std::uint32_t club);
// 0x101b0100: `person` takes the post of `club` (a human club's side post for a human one): the post he held
// at `employer` (the club that has him, or 0) is ended by his status (0x101976b0, 0x10197960), the move is
// announced (0x101b5090), his hiring date and the club's links are set, his deals' flags cleared and the club's
// row renewed (0x1019dd00). A missing record the status needs ends in the game's assertion (the line number
// of that site).
void hire_manager(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t person);
// 0x101bde70: whether `region` is claimed: 1 for a null region, else for a person of the last 16 (flag byte +0x6b
// set, not `exclude`) whose club has a league whose id word +8 is `region`; r3 = 0 or 1.
bool region_claimed(guest::Cpu& c, std::uint32_t region, std::uint32_t exclude);
// 0x101b7bc0: for a club with no manager, files the message of kind 0x1774 (the club, a row score, the flag set
// 0x101b5b20 gives with `person` as its manager, and a draw's parity) to the news desk for `person`; the club is
// left without a manager.
void post_vacancy_news(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t person);
// 0x101b83f0: the board row's reaction to `club`'s manager's results (called for a league link `link`): the league
// object's category (virtual +0x7c) from -3 to +3 moves the row's first rating (+6) by a step and a bound, tells
// the news desk (0x101b8b00), and now and then files a record {1, 0 or 6, club} in the list at +4 or has the
// board review the manager (0x101a8ad0).
void adjust_row_by_category(guest::Cpu& c, std::uint32_t object, std::uint32_t link, std::uint32_t club);
// 0x101b8b00: files the message of kind 0x1781 (the club, the league's id, `step` as a signed byte) with the news
// desk (0x102cc030) unless the event date is past today's.
void post_category_news(guest::Cpu& c, std::uint32_t object, std::uint32_t link, std::uint32_t club, std::uint32_t step);
}

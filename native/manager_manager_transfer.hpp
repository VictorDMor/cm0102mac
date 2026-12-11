#pragma once
// MANAGER_MANAGER.CPP transfer block, written native-first: how a club answers the approach for one of its
// people (0x101a0c20 and 0x101a27d0 are called by TRANSFER_MANAGER.CPP's pending-move pass 0x103e64e0), the
// news of a refusal, and the text of the people a club's owner has lined up (0x1019c590, called by the texts
// at 0x101b7960 and the screens at 0x101c8fb0). Values live in native locals; the guest ABI appears at the
// entries and at the calls to code outside the block. Each routine keeps the original's frame, and the
// registers it holds at its calls where a callee's prologue would save them.
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// 0x101b24d0: files the message of kind 0x1778 (the person, his three names, his club, the club, `amount` as a
// halfword) with the news desk when the desk takes the club's news (0x102cdbf0) and the event date is not past
// today's. Nothing when `person` or `club` is 0.
void post_refusal_news(guest::Cpu& c, std::uint32_t person, std::uint32_t club, std::uint32_t amount);
// 0x101a2480: how `club` takes the approach for `person`: 4 (no reply needed: the deal's kind is 1 or 5, or
// the club's price is under 2,500,000 and its owner's own list holds the person), 0x800, 0x400, 1 or 2 by the
// club's price against the square of its reputation's scale, its level (0x100c9070) and the deal's byte at
// +0x44. The replies other than 4 are filed with 0x101b24d0 (amounts 1, 2, 0x32 or 0x800). `object` is the
// first argument 0x101a27d0 passes, which only goes on to 0x101b24d0.
std::uint32_t approach_reply(guest::Cpu& c, std::uint32_t object, std::uint32_t person, std::uint32_t club);
// 0x101a27d0: the club's row (the table cell `table` points to, 0x4c bytes per club) takes the reply of
// 0x101a2480: its three ratings (+6, +0x14, +0x16, halfwords) are cut by the reply and the deal's byte, the
// third more when the person has a rival (0x100d9480) or the club's owner has one (0x100d9520), then limited
// (+6 to 1 or more, the others to -10000 or more). An assertion (lines 0x20c5, 0x20cc, 0x20d1) when the deal,
// the club or the person is missing.
void apply_reply(guest::Cpu& c, std::uint32_t table, std::uint32_t person, std::uint32_t club);
// 0x101a0c20: the same question put to the club's row in a simpler form: 0 (nothing happens: the deal's
// kind is 1 or 3, the person is held by 0x1070c3f0, the deal byte +0x44 is not positive or the club's level is
// 15 or more where the price is low), 0x200 or 0x800 (the club refuses: the row's ratings are cut by 0x4e2,
// 0x4e2 and 0x2ee, the first kept at 1 or more). r3 = the code.
std::uint32_t refusal_code(guest::Cpu& c, std::uint32_t table, std::uint32_t person, std::uint32_t club);
// 0x1019c590: the text of the people of the club's owner (0x100db060, then 0x100dafa0) that the club can use,
// in three groups (a: lower-rated than the club with a clear deal; b and c: the ones above it, by the +0x5c
// bytes 0x24 and 0x23), written to `buffer` (the original's formats by how many each group holds and the
// club's flags), and, when `ids` is not 0, the ids (word 0 of each person) in the order c, b, a. Returns the
// total count as a signed byte; with no buffer, no owner, no owner record or a club that has a flag
// (0x100c7d00) it empties the buffer and returns 0. The groups sit in the frame where the original keeps them
// (twelve bytes each, which more than three entries overrun into the next group).
std::int32_t people_text(guest::Cpu& c, std::uint32_t buffer, std::uint32_t club, std::uint32_t ids);
}

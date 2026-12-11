#pragma once
// MANAGER_MANAGER.CPP news_b block: the texts of five news items the news item's text builder (0x102be040) calls, and
// the club phrase one of them shares with 0x101b76b0. All are native-first (values in native locals, the guest ABI at
// the calls out of the block); the text goes through the formatter (0x10727890) into the shared news line or a frame
// buffer, then to the output object (0x1074b830) and the names it links (0x1074bab0).
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// The five message texts take the module object (r3, unused by all but 0x101b7de0), the message record (r4: its fields
// come from 0x102cb570 by index), the flag byte (r5: clear is the plain line, set the full text) and the output object
// (r6). The caller ignores everything they leave. The meanings are inferred from the texts.

// 0x101b7de0: a club's message (field 0 the club, 1 the kind byte, 2 a value, 3 a halfword of flags, 4 a flag). Flag
// clear: the club's second name text, then the club is linked. Set: the text by the kind (0: the club's own phrase
// 0x1019d320 and a comparison of the value with the club's strength, or the nation texts; 1 and other: texts by the club
// flag, the nation and 0x100ce250), the club linked first, then the text goes to the output object.
void club_message_text(guest::Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink);

// 0x1019d320: the club's phrase into `buffer` (cleared first). `flags` is a halfword (sign-extended): bit 0 picks the
// nation branch (texts by 0x800, 0x100 and 0x400 and whether the nation's league is the home one), bits 2, 4, 8, 0x40,
// 0x10 and 0x20 pick a text among the groups, and 0x400/0x100/0x800 refine it; bit 2 asks the club's league (a virtual
// method through 0x10781320, TOC -0x7b5c). `object` and `size` are not read.
void club_phrase(guest::Cpu& c, std::uint32_t object, std::uint32_t club, std::uint32_t flags, std::uint32_t buffer,
                 std::uint32_t size);

// 0x101b70b0: a message about a club, a code (a halfword) and a competition. Flag clear: a plain line. Set: the text by
// the code (a table of cases and a default), with the nation's text for the club in the frame and the competition's
// name; the club (kind 0x7d5) and the competition (0x7d0) are linked.
void club_code_text(guest::Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink);

// 0x101b8c10: a message about a club, a competition and a kind byte. The nation's text goes into the frame (a fixed text
// when the club has no nation); flag clear: that text alone; set: the text by the kind (3, 2, 0, -1, -2, other). The
// club and the competition are linked.
void club_kind_text(guest::Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink);

// 0x101b8fb0: a message about a club and a person with three words. Flag clear: a plain line. Set: the person's text
// from the three words (0x100cb590), the line, the club (0x7d5) and, when the person is shown (0x100cbde0), the person's
// text (0x7db).
void club_person_text(guest::Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink);

// 0x101b94d0: the news item of a match result. Flag clear: a short text by the bits of field 0, naming the clubs of
// fields 1 and 2 (fields 1 and 2 are clubs); flag set: eighteen fields and the rest read by 0x1030dee0 into a record,
// the score text, the club's news item 0x101b9b50 (its eight extra arguments at sp + 0x38), the fixture's check
// (0x1029eb20), and the clubs, the competition and up to three people linked (0x7d5, 0x7d0, 0x7db) and, when the
// check answers, the score text (0x7d3).
void match_news_text(guest::Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink);
}

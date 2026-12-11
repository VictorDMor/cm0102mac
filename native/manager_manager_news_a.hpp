#pragma once
// MANAGER_MANAGER.CPP news_a block, written native-first: the texts of seven news messages, called from NEWS.CPP's
// message builder 0x102be040 through its table of text routines (r3 the owning object, unused here, r4 the message
// record, r5 the flag, r6 the output object). Each reads the message's fields through 0x102cb570, formats a text into a
// buffer (0x10727890), hands it to the output object (0x1074b830) and appends names to it (0x1074bab0, the text's
// links); the flag's low byte clear builds the headline, set the full body. Text only: no draw, no record of the game
// written. The frames keep the original's size and the registers it holds at each call (see the .cpp files).
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::manager_manager {
// 0x101abf90: message 6003. Fields: a club and a byte (non-zero: the second wording). The sentence goes to a buffer of
// the frame, names the club and is followed by the club's name link; the flag picks between two pairs of wordings.
void news_text_6003(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101ac130: message 5008. Fields: a number, a club and a number. The headline has one wording; the full body takes
// one of three by (first + third) % 3 (signed: 0, 1, or the rest) naming the club's short form.
void news_text_5008(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101b2190: message 6005. Fields: a person with a name (three ids), a club (headline) or two clubs and a kind (full:
// 0xb, 0xf and 0xd take the first wording of the two).
void news_text_6005(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101b2620: message 6008. Fields: a person with a name, a club and a halfword of flags (0x800, 0x400, 0x1, 0x200,
// in that order of priority) that picks the wording.
void news_text_6008(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101b1980: message 6006. Fields: a person with a name, a byte (a side), two clubs, and (full) a halfword (0, 1, 2 or
// other) that picks the group of wordings; a side names the 0x100c6bf0 word, a move within one club has its own.
void news_text_6006(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101b2f40: message 6007. Fields: a person with a name, a club, a second name (-1: none), two bytes (a kind 1..4 and a
// mode) and two words that pick the wording; a club the flag test 0x100c7d00 singles out and whose nation exists is
// named by its nation.
void news_text_6007(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
// 0x101b3c90: message 6000. Fields: a person (for an id among the last sixteen of the people, his name is joined from
// two name records of the message), a club, bytes (a kind, a side, a group) that pick the wording through the original's
// two jump tables, and a second name (-1: none).
void news_text_6000(guest::Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out);
}

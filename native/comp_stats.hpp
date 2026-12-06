#pragma once
// COMP_STATS.CPP, a competition's statistics object (tools/comp_stats_audit.py): one row per club (0x7c bytes) and
// one per player (0x30 bytes), each array kept sorted by the statistic last asked for and re-sorted by id before a
// lookup. Written native-first (CLAUDE.md, 2026-11-06): native locals inside, the guest ABI at the edge
// (comp_stats_adapter.cpp). The routines that can reach a sort keep the original's frame, so that the sort and its
// comparators leave their stack bytes where the readers of the stack contract find them
// (tools/stack_contract.py module COMP_STATS.CPP: MAIN.CPP 0x10776940/0x10776a40 and the import bridge 0x10bf7bbc
// read what the comparators leave).
#include "guest_abi.hpp"
#include <cstdint>

namespace cm::aot::comp_stats {
// 0x10457dc0: statistic `kind` (1..19) of a club row, as a single-precision value; 0.0 and an assertion for a null
// row or another kind.
double club_value(guest::Cpu&, std::uint32_t stats, std::uint32_t row, std::int8_t kind);
// 0x10458340: statistic `kind` (1..18) of a player row; the ratios ask for the player's club row.
double player_value(guest::Cpu&, std::uint32_t stats, std::uint32_t row, std::int8_t kind);
// 0x10457d00 / 0x10458280: the statistic of a club (player) record, through its row; 0.0 without one. `kind` is the
// caller's whole word (the statistic reads its low byte, signed; the assertion of a null record holds the word).
double club_stat(guest::Cpu&, std::uint32_t stats, std::uint32_t club, std::uint32_t kind);
double player_stat(guest::Cpu&, std::uint32_t stats, std::uint32_t player, std::uint32_t kind);
// 0x10459b50 / 0x10459cb0: the row of a club (player) record, sorting the rows by id first if they are not; 0 when
// there is none.
std::uint32_t find_club_row(guest::Cpu&, std::uint32_t stats, std::uint32_t club);
std::uint32_t find_player_row(guest::Cpu&, std::uint32_t stats, std::uint32_t player);
// 0x10460e70 / 0x10460f50: the comparators of the club and player rows under the statistic in the object at TOC
// -0x3770 (descending, ascending for club kind 11 and player kind 18; ties and unordered values by id).
std::int32_t compare_club_rows(guest::Cpu&, std::uint32_t first, std::uint32_t second);
std::int32_t compare_player_rows(guest::Cpu&, std::uint32_t first, std::uint32_t second);
// 0x10461530 / 0x104615e0: sort the rows by the leader's statistic and record the leader; 0 without rows.
std::uint32_t record_club_leader(guest::Cpu&, std::uint32_t stats);
std::uint32_t record_player_leader(guest::Cpu&, std::uint32_t stats);

// For the heapsort's native stretch (qsort4x.cpp NativeOrder): the comparators' answer (< 0) on copies of two rows,
// and whether every comparison of a sort of `count` rows at `rows` can be answered so (no assertion, no sort of the
// club rows by a lookup, the C++ owner routed).
bool club_rows_precede(guest::Cpu&, const std::uint8_t* first, const std::uint8_t* second);
bool player_rows_precede(guest::Cpu&, const std::uint8_t* first, const std::uint8_t* second);
bool club_order_ready(guest::Cpu&, std::uint32_t rows, std::uint32_t count, std::uint32_t width);
bool player_order_ready(guest::Cpu&, std::uint32_t rows, std::uint32_t count, std::uint32_t width);
}

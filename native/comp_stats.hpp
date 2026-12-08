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

// Block 2a (comp_stats_update.cpp, comp_stats_records.cpp): rows added, results taken in, the records they break.
// 0x1045a7f0: whether the object records statistic `kind` (0 when the competition is friendly; kind 2 only in a current
// competition (COMP_UTIL 0x104646d0), kind 8 not in a competition of kind 4).
bool records_statistic(guest::Cpu&, std::uint32_t stats, std::int8_t kind);
// 0x10457490: set byte +0x75 of the club's row, adding the row when there is none; the row's address (the flag's cell
// after the assertion of a null club, which the original leaves in r3).
std::uint32_t set_club_row_byte(guest::Cpu&, std::uint32_t stats, std::uint32_t club, std::uint32_t value);
// 0x104571f0: fill a new club row from the club's history entry (bsearch in the table `history`, four counts with
// their dates), dropping the entry from the table (the table is freed with its last entry).
void fill_club_row(guest::Cpu&, std::uint32_t history, std::uint32_t row);
// 0x10460b60 / 0x10460ce0: add a row for a club (player, with its person index), growing the array by 2 (22) rows,
// and return it (0 for a null record; a failed allocation ends the game's run).
std::uint32_t add_club_row(guest::Cpu&, std::uint32_t stats, std::uint32_t club);
std::uint32_t add_player_row(guest::Cpu&, std::uint32_t stats, std::uint32_t player, std::uint32_t person);
// 0x10457540: add the lineup of a match record (two sides of 20 slots) to the totals at +0x5d0; 0 for a record that is
// not a played match (+0x4c set).
bool add_match_totals(guest::Cpu&, std::uint32_t stats, std::uint32_t match);
// 0x104537b0: a competition's statistics after one match result (comp_stats_result.cpp): for each side the club's row,
// the records its figures break (flags +0x5b4.., pending +0x5cb), the club's discipline fines and the players' rows; at the
// end the match's lineup goes into the totals. `first_points`, `second_points` (r6, r7: halfwords the original also leaves
// in its caller's parameter area) are the two sides' scores. 1, or 0 after an assertion (a null fixture or match record).
std::uint32_t apply_result(guest::Cpu&, std::uint32_t stats, std::uint32_t fixture, std::uint32_t extra, std::uint32_t first_points,
                           std::uint32_t second_points);
// 0x10461390: count, among the competition's entries of the table at TOC -0x7a34, how often each value occurs; keep
// the most frequent in the object (+0x2c, +0x30), and say whether it changed.
bool tally_leading_entry(guest::Cpu&, std::uint32_t stats);
// 0x10456290: take a result in: the tally, the club and player leaders and their records (flags +0x5b4..+0x5ca,
// pending +0x5cb), the result counter; always 1.
std::uint32_t after_result(guest::Cpu&, std::uint32_t stats);
// 0x104573c0: one news item for each record flag set (kinds 1..22), through fill_record_news; 0 when none is pending.
bool flush_record_news(guest::Cpu&, std::uint32_t stats);
// 0x10461800 / 0x10462020: write a record's fields of kind 1..22 as a news item (NEWS 0x102cb4b0), and read them back
// from one (NEWS 0x102cb570) for the screen; 0 after an assertion (null record or news, kind outside 1..22).
bool fill_record_news(guest::Cpu&, std::uint32_t competition, std::uint32_t record, std::uint32_t kind, std::uint32_t news);
bool read_record_news(guest::Cpu&, std::uint32_t news, std::uint32_t competition, std::uint32_t record, std::uint32_t kind);

// Block 3a (comp_stats_lifecycle.cpp): the object's construction, reset and destruction, and the routines they share.
// 0x104533a0: build the object at `stats` for a competition record (dates, empty arrays and record blocks, the store of
// kept records made by the first object alive; an allocation failure ends the game's run); `stats`.
std::uint32_t construct(guest::Cpu&, std::uint32_t stats, std::uint32_t competition);
// 0x104536c0: free the arrays, the store with the last object and the history table, and the object itself when
// `release` (a halfword) is positive; `stats` (0 for none).
std::uint32_t destroy(guest::Cpu&, std::uint32_t stats, std::uint32_t release);
// 0x104564a0: start over: with `keep` (a byte, non-zero) the best records are first copied out and stored for the
// competition's season; then the best-record block is cleared, the history table rebuilt and the row arrays freed; 1.
std::uint32_t reset(guest::Cpu&, std::uint32_t stats, std::uint32_t keep);
// 0x10456750 .. 0x10456f10 (kind 22 .. 1): copy the fields of the record of `kind` (1..22) from `source` to `dest`;
// the two blocks of 22 records have the kinds' offsets in common (comp_stats_lifecycle.cpp), a stored entry's too.
void copy_record(guest::Cpu&, std::uint32_t kind, std::uint32_t dest, std::uint32_t source);
// 0x1045efd0: copy a whole record block (the 22 records, 0x2bc bytes of fields) from `source` to `dest`.
void copy_record_block(guest::Cpu&, std::uint32_t dest, std::uint32_t source);
// 0x104616f0: set a record block to "nothing yet" (ids, counts and the leader's value -1); 1, or 0 after an assertion
// for a null block.
std::uint32_t clear_record_block(guest::Cpu&, std::uint32_t block);
// 0x10456f30: rebuild the history table (one 0x1c-byte entry per club row: its id and four counts with their dates),
// sorted by id.
void rebuild_history(guest::Cpu&, std::uint32_t stats);
// 0x10462a30: the comparator of the history table's entries and of the lookups in it: first word minus first word.
std::int32_t compare_first_words(guest::Cpu&, std::uint32_t first, std::uint32_t second);

// For the heapsort's native stretch (qsort4x.cpp NativeOrder): the comparators' answer (< 0) on copies of two rows,
// and whether every comparison of a sort of `count` rows at `rows` can be answered so (no assertion, no sort of the
// club rows by a lookup, the C++ owner routed).
bool club_rows_precede(guest::Cpu&, const std::uint8_t* first, const std::uint8_t* second);
bool player_rows_precede(guest::Cpu&, const std::uint8_t* first, const std::uint8_t* second);
bool club_order_ready(guest::Cpu&, std::uint32_t rows, std::uint32_t count, std::uint32_t width);
bool player_order_ready(guest::Cpu&, std::uint32_t rows, std::uint32_t count, std::uint32_t width);

// Block 3b (comp_stats_storage.cpp): the history export and the save file's reader and writer.
// 0x1045ec10: 500 rows of 0x2c0 bytes (the season, then a record block) for the screen: the current records, the
// previous ones and the kept history of the competition; the count of rows used goes to `count_at`; the rows (0 and an
// assertion when the allocation fails).
std::uint32_t export_records(guest::Cpu&, std::uint32_t stats, std::uint32_t count_at);
// 0x1045f6a0 / 0x10460230: read the object from, and write it to, a save file; false after an assertion (a null file, a
// failed allocation, a short read or write), which ends the game's run too, except for a null file.
bool load_from_file(guest::Cpu&, std::uint32_t stats, std::uint32_t file);
bool save_to_file(guest::Cpu&, std::uint32_t stats, std::uint32_t file);

// Block 4a (comp_stats_tables.cpp): the tables other modules' simulation reads.
// 0x10459db0: the club rows sorted by statistic `kind` (a byte), at most `limit` (negative: all) and, unless the statistic
// counts results (3, 4, 5), only those with a value, copied into a new block (new_block; 0 and an assertion when it fails,
// 0 when there are none); their number goes to `count_at`.
std::uint32_t club_table(guest::Cpu&, std::uint32_t stats, std::uint32_t kind, std::uint32_t count_at, std::int32_t limit);
// 0x1045a060: the 0x14-byte statistic group of a club row (the count, two halves of its dates) copied.
void copy_statistic_group(guest::Cpu&, std::uint32_t to, std::uint32_t from);
// 0x1045a0a0: the same for the player rows (statistic 17 sorts the club rows by id first), keeping the ones whose person's
// record has a class in `mask` (a halfword; -1: every one) and a value; the rows of the table are 0x30 bytes.
std::uint32_t player_table(guest::Cpu&, std::uint32_t stats, std::uint32_t kind, std::uint32_t count_at, std::int32_t limit,
                           std::uint32_t mask);
// 0x10462a40: the class of a person record for the nation awards: 1 (a 20 at +0xf), 4, 0x10 or 0x40.
std::uint32_t player_class(guest::Cpu&, std::uint32_t record);
// 0x10462870: walk the competition and the ones above it (index +0x30, table +0xc), asking each whether the club belongs to
// it (virtual +0x88); the first that does fills a row of its own (virtual +0x8c) whose three bytes (+0x77, +0x76, +0x78)
// go to the outputs, and the answer is 1. Without one, the lookup of the club's row gives the bytes, and the answer is 0.
std::uint32_t club_bytes_through_chain(guest::Cpu&, std::uint32_t stats, std::uint32_t club, std::uint32_t first_at,
                                       std::uint32_t second_at, std::uint32_t third_at);
// 0x1045c9e0: the text of a news item for a record that 0x10461800 wrote, appended to the text object `text` (NEWS.CPP
// 0x102be040): the sentence of the record's kind (1..22) with the links of its clubs, competition, person and match; 1, or 0 after
// an assertion (a null text or item, a kind outside 1..22).
std::uint32_t news_text(guest::Cpu&, std::uint32_t stats, std::uint32_t item, std::uint32_t text);

// Block 4b (comp_stats_screens.cpp): the texts of the competition-statistics screens and printouts (COMP_SCREENS, PRINTOUTS). They
// keep the original's frames, registers at each call and callees (the formatter, the name and date routines), so the texts and
// the buffers' leftovers are the original's. Each returns 0 after an assertion (a null buffer or a size under the minimum, a null
// row or text, a kind outside the table).
// 0x10457800 / 0x10457a80: the title of club (player) statistic `kind` (1..17) into `buffer` (at least 0x33 bytes); `size` is its size.
bool club_statistic_title(guest::Cpu&, std::int8_t kind, std::uint32_t buffer, std::int32_t size);
bool player_statistic_title(guest::Cpu&, std::int8_t kind, std::uint32_t buffer, std::int32_t size);
// 0x10458c10: the text of statistic `kind` (1..17; the caller's whole word) of a club row into `buffer` (0x33 bytes at least): a
// default text first ("----", or "0" for the kinds that count nothing); `mode` (a byte) asks kind 12 for its second figure.
bool club_statistic_text(guest::Cpu&, std::uint32_t row, std::uint32_t kind, std::uint32_t buffer, std::int32_t size, std::uint32_t mode);
// 0x104591e0: the same for a player row (kinds 1..17: the counts, then the ratios, which ask the player's club for its games).
bool player_statistic_text(guest::Cpu&, std::uint32_t stats, std::uint32_t row, std::uint32_t kind, std::uint32_t buffer, std::int32_t size,
                           std::uint32_t mode);
// 0x1045a3c0: the name of the scope of a record (1: "All Time", 2: "Current") into `buffer` (0x32 bytes at least).
bool scope_title(guest::Cpu&, std::int8_t kind, std::uint32_t buffer, std::int32_t size);
// 0x1045a510: the name of record `kind` (1..22) into `buffer` (0x32 bytes at least).
bool record_title(guest::Cpu&, std::int8_t kind, std::uint32_t buffer, std::int32_t size);
// 0x1045a8a0: the text of record `kind` of the current records (`which` 1, the block at +0x2c) or the best ones (+0x2e8) into `text`,
// after the leader's record is made (kinds 8 and 18); 1 (0 after an assertion).
bool record_text(guest::Cpu&, std::uint32_t stats, std::uint32_t which, std::uint32_t kind, std::uint32_t text);
// 0x1045a9d0: the sentence of record `kind` (1..22) of the record block `block`, appended to the text object `text` after resetting it,
// with the links of its clubs, competition, person and match (the news text of block 4a, comp_stats_news.cpp, reads the block from a news
// item and tells it in the same way).
bool tell_record(guest::Cpu&, std::uint32_t stats, std::uint32_t block, std::uint32_t kind, std::uint32_t text);
}

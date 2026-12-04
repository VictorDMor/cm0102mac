#pragma once
// MATCH_STATS.CPP (tools/match_stats_audit.py): the ring of match records the game keeps in a scratch file, with a 12-byte index
// entry per record. After a match (0x1029e9e0) the record is built from the match object (0x1029f920: teams, players, the
// incidents sorted by 0x102a0f80, the weather) and stored (0x1029eec0) at the slot the fixture names or at the next slot of the
// bucket 0x1029f320 picks (0..3 by human clubs and competition kind), unless a human club's match with the flag byte is kept off
// the file. The store's lifecycle is the other seven: the constructor (0x1029e610: finds the scratch file's spec, loads the index from the
// save or allocates it and writes the empty file), the destructor, the slot query (does slot n hold this fixture), the record reader, the
// fixture lookup (the FIX_MAN row of a slot) and the index's load and save (a zip member of the save).
// Native-first (CLAUDE.md, 2026-11-06): native locals, one frame at each entry, the guest ABI at the edge. Dependencies still
// generated or owned by other modules are called through the dispatcher: MATCH_EVENTS 0x10204710, LANGLIB 0x10739de0,
// SQUAD_MANAGER 0x104ad840 / 0x104add10 / 0x104ae570, WEATHER 0x10433410, FINANCE 0x100f95e0, FORMATION 0x10111240, TACTICS 0x103b0a00.
// No RNG in the module.
#include "guest_abi.hpp"
#include <array>

namespace cm::aot::match_stats {
using guest::Cpu;
inline constexpr std::array<std::uint32_t, 12> entries{0x1029e610, 0x1029e970, 0x1029e9e0, 0x1029eb20, 0x1029ec40, 0x1029eec0,
                                                       0x1029f320, 0x1029f600, 0x1029f920, 0x102a07b0, 0x102a0bd0, 0x102a0f80};

// The store's index object (0x1029e610 builds it, 0x102a07b0 loads it, 0x102a0bd0 saves it): +0 the entries (12 bytes each), +4 their
// count, +8..+0x14 the next free slot of each of the four buckets, +0x18 a word the save keeps (0 in a new index; nothing in the unit
// reads it), +0x1c the number of slots (a bucket owns a quarter of them). A new index has count and capacity equal.
namespace index {
inline constexpr std::uint32_t entries = 0x00, count = 0x04, cursors = 0x08, saved_word = 0x18, capacity = 0x1c;
inline constexpr std::uint32_t size = 0x20;  // the bytes the unit touches
inline constexpr unsigned buckets = 4;
}
// One index entry: the two clubs' ids and the fixture's date halfwords, as 0x1029eb20 compares them with a fixture.
struct IndexEntry {
    static constexpr std::uint32_t size = 12;
    static constexpr std::uint32_t first_club = 0x00, second_club = 0x04, date_b = 0x08, date_a = 0x0a;  // words, then halfwords
    Cpu& c;
    std::uint32_t at;
};

// The row 0x1029f600 copies out of FIX_MAN's list (0x50 bytes: the fixture the match record was made from).
namespace fixture_row {
inline constexpr std::uint32_t size = 0x50;
}
// The fixture (the game's match row) fields these routines read.
namespace fixture {
inline constexpr std::uint32_t competition = 0x00,  // word: compared with the human club's competition cell (0x1029e9e0)
    slot = 0x08,                                    // word: the record's slot in the file, -1 when it has none yet
    first_club_id = 0x0c, second_club_id = 0x10, competition_record = 0x14, first_club = 0x1c, second_club = 0x20,
    date_a = 0x28, date_b = 0x2a,                   // halfwords
    round_code_30 = 0x30, round_code_32 = 0x32,     // halfwords: the codes the bucket's kind 8 tests
    kind = 0x3a,                                    // signed byte: 0..9 index 0x1029f320's jump table
    played = 0x40, away_played = 0x41;              // signed bytes (inferred: a side's lineup is kept)
}
// The match object's fields these routines read (the record copies them).
namespace match {
inline constexpr std::uint32_t kind = 0x00,         // byte, copied to the record
    team_stats = 0x210,                              // twenty halfwords, copied whole
    teams = 0xe03c,                                  // two 0x36-byte team rows
    formation = 0xae2c, formation_stride = 0x18e0,   // per team: the formation object 0xae2c + team * 0x18e0
    stadium_index = 0x3100, fixture = 0x3118, rows = 0x311c, side_stride = 0x2350, row_size = 0x1c4,
    captain_a = 0x77c5, captain_b = 0x77c6, level = 0x7929, minute = 0x7948, half_794a = 0x794a, half_794c = 0x794c,
    incidents = 0x79f4,                              // the incident list object
    supervisor = 0xe034, competition = 0xe0b4;
}

// The record (0xdfc bytes).
namespace record {
inline constexpr std::uint32_t size = 0xdfc;
inline constexpr std::uint32_t first_club_id = 0x00, second_club_id = 0x04, date_b = 0x08, date_a = 0x0a,  // from the fixture
    team_stats = 0x0c,                    // twenty halfwords, match + 0x210 + 2 n
    competition = 0x34, income = 0x38, stadium = 0x3c, supervisor = 0x40,  // words
    kind = 0x4c,                          // byte: the match object's byte 0; a nonzero one keeps a human club's match off the file
    minute_eleventh = 0x4e, half_50 = 0x50, half_52 = 0x52,
    flags = 0x54,                         // byte: 1 for levels 1 and 4 and for incidents 0x2000 and 0x2008
    incidents = 0x55,                     // up to fifty 4-byte incidents, then a byte of 0xff if fewer
    teams = 0x120, events_summary = 0xde8,  // two 0x664-byte team blocks; sixteen bytes MATCH_EVENTS fills
    weather = 0xdf8;                      // four bytes WEATHER fills
inline constexpr unsigned max_incidents = 0x32;
}
// One incident (4 bytes): byte 0 holds the incident's order (times 2) with the low bit the sign flag until the sort has used it,
// then the flag alone; byte 1 a detail; byte 2 the category 1..8 (the sort's first key, 1..3 and 7..8 as groups); byte 3 a value
// (the sort's second key, unsigned).
namespace incident {
inline constexpr std::uint32_t size = 4, flag_and_order = 0, detail = 1, category = 2, value = 3;
}
// A team block (0x664 bytes): the team's 0x34-byte tactic summary, the two lineups' formation columns, the player slots.
namespace team {
inline constexpr std::uint32_t size = 0x664, summary = 0x00, captain = 0x34, sub_captain = 0x35, formation_a = 0x36, formation_b = 0x4c,
    pool_value = 0x64, referee_id = 0x68, referee_halves = 0x6c, form = 0x72, players = 0x74;
inline constexpr unsigned lineup = 11, player_count = 20;
}
// A player slot (0x4c bytes).
namespace player_slot {
inline constexpr std::uint32_t size = 0x4c, person = 0x00, club_person = 0x04, word_08 = 0x08, word_0c = 0x0c, word_10 = 0x10,
    registration_b = 0x14, registration_a = 0x16, registration_c = 0x18, squad_number = 0x1c, row_state = 0x1d, row_role = 0x1e,
    row_1c = 0x1f, scaled_rating = 0x20, shirt = 0x36 /* halfword */;
}

// 0x1029e9e0: builds the match's record into `record` (0x1029f920) and stores it (0x1029eec0) unless a human club plays it with
// the record's kind byte set. Returns 1; a null match or record is the original's reported assertion (lines 0xad and 0xb5), which
// clears the shared success flag and returns 0.
std::uint32_t after_match(Cpu&, std::uint32_t index, std::uint32_t match, std::uint32_t record);
// 0x1029eec0: writes `record` (after filling its events summary through MATCH_EVENTS) into the scratch file at the fixture's slot,
// or at the next slot of the fixture's bucket (then stored in the fixture), and updates the slot's index entry. Returns 1; any
// null argument, a failed open, seek or write is a reported assertion (lines 0x156, 0x15e, 0x166, 0x172, 0x17f, 0x18d, 0x1a3)
// that clears the success flag, closes the file and returns 0.
std::uint32_t store_record(Cpu&, std::uint32_t index, std::uint32_t fixture, std::uint32_t record, std::uint32_t incidents);
// 0x1029f320: the bucket 0..3 of a fixture: 0 when either club has a live human manager, 3 for a flagged record in a flagged run,
// else by whether the fixture was played, the database's answer and the competition kind. Returns the bucket (a signed byte).
std::int8_t bucket(Cpu&, std::uint32_t index, std::uint32_t fixture, std::uint32_t record);
// 0x1029f920: builds the record from the match object (`service` is unused). `flag` (its low byte) set keeps the income word 0 and
// takes each lineup's sub-captain from the tactics object. Returns 1; a null match or record is a reported assertion (lines
// 0x2bd and 0x2c5) that clears the success flag and returns 0. The sort of the incidents runs at the original's stack pointer
// (CLAUDE.md, per-reader stack contract: `tools/stack_contract.py module MATCH_STATS.CPP`).
std::uint32_t build_record(Cpu&, std::uint32_t service, std::uint32_t match, std::uint32_t record, std::uint32_t flag);
// 0x102a0f80: the incidents' qsort comparator (a and b point at 4-byte incidents). Categories 1..3 count as equal, so do 7 and 8;
// else the categories (signed) decide, then the value (unsigned), then the order (byte 0 halved, signed).
std::int32_t compare(Cpu&, std::uint32_t a, std::uint32_t b);

// ---- the store's lifecycle (match_stats_index.cpp, match_stats_persist.cpp) ----------------------------------------------------
// 0x1029e610: builds the index in `index` for `capacity` slots. With a save's zip file the index is loaded from it (0x102a07b0) and a
// load that succeeds is the end. Otherwise (no file, or the load failed) it allocates the entries, sets the count, the capacity and the
// four cursors (0, a quarter, a half, three quarters of the capacity), and writes `capacity` zero records into a new scratch file. The
// scratch file's spec is looked up first (0x1077fee0, through the unit's two pascal strings), asking the player to insert the CD until
// it is found. A failed allocation reports and exits the game (0x1076f7d0); a failed open or write reports and returns the object with
// the file's records unwritten. Returns `index`.
std::uint32_t construct_index(Cpu&, std::uint32_t index, std::uint32_t zip_file, std::int32_t capacity);
// 0x1029e970: frees the entries (0x10773610) and zeroes the pointer and count; with `deleting` above 0 (a halfword) frees the object
// (0x107735a0) too. A null object does nothing. Returns `index`.
std::uint32_t destroy_index(Cpu&, std::uint32_t index, std::uint32_t deleting);
// 0x1029eb20: whether slot `n` of the index holds a fixture with these two clubs, in either order, and these two date halfwords (the
// low 16 bits of each). -1 is no slot (0 without a report); another slot out of range is the reported assertion at line 0xea.
std::uint32_t slot_holds(Cpu&, std::uint32_t index, std::int32_t n, std::uint32_t first_club, std::uint32_t second_club, std::uint32_t date_b,
                         std::uint32_t date_a);
// 0x1029ec40: reads record `n` (0xdfc bytes) from the scratch file into `buffer`. 1 when read. -1 is no record (0 without a report); a slot
// out of range (line 0x118), a null buffer (0x120), a failed open (0x128), seek (0x12f) or read (0x137) is a reported assertion; the file is
// closed after a failed seek or read.
std::uint32_t read_record(Cpu&, std::uint32_t index, std::int32_t n, std::uint32_t buffer);
// 0x1029f600: finds, in FIX_MAN's list for the dates and first club of slot `n`, the fixture whose first or second club is the slot's second
// club, and copies its 0x50 bytes to `out`. 1 when found; 0 when the list holds none. A slot out of range (line 0x27b) or a null `out`
// (0x283) is a reported assertion. The list's iterator lives in this frame (sp + 0x50) and is destroyed on every path.
std::uint32_t find_fixture(Cpu&, std::uint32_t index, std::int32_t n, std::uint32_t out);
// 0x102a07b0 / 0x102a0bd0: the index from / to a zip member of the save (name at pool +0x85, mode read / write): the count, the entries
// (12 bytes each), the four cursors, the capacity, then the saved word. Load allocates the entries (0x107735f0) between the count and the
// entries. Each short transfer (or null file, open or allocation) is a reported assertion and returns 0, closing the member except where
// it was never opened; a save whose member cannot be opened also exits the game (0x1076f7d0). Both return 1 when the whole index went through.
std::uint32_t load_index(Cpu&, std::uint32_t index, std::uint32_t zip_file);
std::uint32_t save_index(Cpu&, std::uint32_t index, std::uint32_t zip_file);
}

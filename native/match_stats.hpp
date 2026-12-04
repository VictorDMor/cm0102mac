#pragma once
// MATCH_STATS.CPP (tools/match_stats_audit.py): the ring of match records the game keeps in a scratch file, with a 12-byte index
// entry per record. After a match (0x1029e9e0) the record is built from the match object (0x1029f920: teams, players, the
// incidents sorted by 0x102a0f80, the weather) and stored (0x1029eec0) at the slot the fixture names or at the next slot of the
// bucket 0x1029f320 picks (0..3 by human clubs and competition kind), unless a human club's match with the flag byte is kept off
// the file. The other seven routines of the unit (the constructor and destructor, the slot query, the record reader, the fixture
// lookup, the index's load and save) are not in this header yet.
// Native-first (CLAUDE.md, 2026-11-06): native locals, one frame at each entry, the guest ABI at the edge. Dependencies still
// generated or owned by other modules are called through the dispatcher: MATCH_EVENTS 0x10204710, LANGLIB 0x10739de0,
// SQUAD_MANAGER 0x104ad840 / 0x104add10 / 0x104ae570, WEATHER 0x10433410, FINANCE 0x100f95e0, FORMATION 0x10111240, TACTICS 0x103b0a00.
// No RNG in the module.
#include "guest_abi.hpp"
#include <array>

namespace cm::aot::match_stats {
using guest::Cpu;
inline constexpr std::array<std::uint32_t, 5> entries{0x1029e9e0, 0x1029eec0, 0x1029f320, 0x1029f920, 0x102a0f80};

// The store's index object (0x1029e610 builds it): +0 the entries (12 bytes each), +8..+0x14 the next free slot of each of the
// four buckets, +0x1c the number of slots (a bucket owns a quarter of them).
namespace index {
inline constexpr std::uint32_t entries = 0x00, cursors = 0x08, capacity = 0x1c;
inline constexpr unsigned buckets = 4;
}
// One index entry: the two clubs' ids and the fixture's date halfwords, as 0x1029eb20 compares them with a fixture.
struct IndexEntry {
    static constexpr std::uint32_t size = 12;
    static constexpr std::uint32_t first_club = 0x00, second_club = 0x04, date_b = 0x08, date_a = 0x0a;  // words, then halfwords
    Cpu& c;
    std::uint32_t at;
};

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
}

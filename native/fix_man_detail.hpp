#pragma once
// FIX_MAN.CPP's records and constants (tools/fix_man_audit.py). Blocks add the names they need here, once.
#include "guest_abi.hpp"
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace cm::aot::fix_man {
// TOC slots. The unit's own (the audit pins them) and the game's cells it reads.
namespace toc {
constexpr std::int32_t pool = -0x4798;          // the unit's strings (see pool_offset)
constexpr std::int32_t halfword_table = -0x479c; // ten halfwords read by 0x10489900
constexpr std::int32_t cases_9900 = -0x47a0;     // jump table of 0x10489900 (11 cases)
constexpr std::int32_t cases_ce90 = -0x47a4;     // jump table of 0x1048ce90 (7 cases)
constexpr std::int32_t cd_name = -0x4794, cd_volume = -0x4790;  // the Pascal strings the constructor's CD check joins
constexpr std::int32_t legs_list = -0x6178;      // the cell of the global list of fixture legs (0x1098d368, 0x10 bytes; check_fixture_legs.tmp)
constexpr std::int32_t club_dates = -0x6174;     // the cell holding the clubs' date array (one halfword per club; club_dates.tmp)
constexpr std::int32_t depth = -0x3760;          // small data in the TOC itself: 0x104888f0's retry count (lwz r,-0x3760(r2))
constexpr std::int32_t list_kinds = -0x73f0;     // byte: how many fixture lists a day slot holds (the competition kinds)
constexpr std::int32_t manager = -0x7a60;        // cell: the fixture manager (the first season object)
constexpr std::int32_t today = -0x7b80;          // the game's current date (DATE.CPP's halfword pair)
constexpr std::int32_t club_count = -0x7b50;     // cell: the number of clubs
constexpr std::int32_t records = -0x7bbc;        // cell: the 0x6c-byte competition records, by id
constexpr std::int32_t clubs = -0x7be8;          // cell: the 0x248-byte club records
constexpr std::int32_t competitions = -0x7b5c;   // cell: the competition objects, one pointer per competition id
constexpr std::int32_t row_table = -0x7548, row_count = -0x7568;  // cells: the 0x50-byte rows a fixture's +4 id indexes (database 'rows_50'), and their count (block 2)
constexpr std::int32_t save_version = -0x7b74;   // cell of the cell holding the career's save version (block 2: the legs exist from 0x3e030)
constexpr std::int32_t friendly_competition = -0x7aa8;  // cell: the id of the friendly competition (block 3c)
constexpr std::int32_t news = -0x7bf0;           // cell: the news manager (block 3c)
constexpr std::int32_t stats_owner = -0x7b34;    // cell: the object 0x104aafa0 (the friendly check of a date) belongs to (block 3c)
constexpr std::int32_t fixture_rules = -0x7b54;  // cell: the object 0x10494d20 asks whether a competition is a friendly one (block 3c)
constexpr std::int32_t message = -0x7ba8, success = -0x7bac;  // the assertion's buffer and the success flag it clears
}
constexpr std::uint32_t club_record_size = 0x248, competition_record_size = 0x6c;

// Offsets in the unit's string pool (TOC -0x4798).
namespace pool_offset {
constexpr std::uint32_t insert_cd = 0x00, insert_cd_text = 0x0a, unit_name = 0x37, version_format = 0x43, error = 0x50;
constexpr std::uint32_t fixtures_file = 0x56, temp_folder = 0x66, write_mode = 0x6f, read_mode = 0x72;
constexpr std::uint32_t club_dates_file = 0xd8, legs_file = 0xe7;
}

// A season object: the fixtures of one year (0x1184 bytes). Slot `slot` (0..2) of day `day` (0..365) is a pointer to an
// array of list_kinds list pointers, one list per competition kind (the kind is COMP.CPP 0x10451800 of the competition).
// The objects form a chain through `next`; only the first (`primary`) owns the clubs' date array.
namespace season {
constexpr std::uint32_t days = 0x16e, slots = 3, day_size = 0xc;   // days[366][3]
constexpr std::uint32_t pending = 0x1128;   // list of 0xe4-byte news items for clashes (0x10488ff0), 0 when none
constexpr std::uint32_t next = 0x112c;      // the next season's object, 0 when none
constexpr std::uint32_t year = 0x1130;      // halfword
constexpr std::uint32_t leap = 0x1132;      // byte: 1 in a leap year (DATE.CPP 0x10718440)
constexpr std::uint32_t file_name = 0x1133; // "fixtures_<year>.tmp", written by sprintf before each load and save
constexpr std::uint32_t primary = 0x1183;   // byte: the first object of the chain
constexpr std::uint32_t size = 0x1184;
inline constexpr std::uint32_t slot(std::uint32_t day, std::uint32_t slot) { return day * day_size + slot * 4; }
}

// A fixture (0x50 bytes), as cup_base_result_detail.hpp names it; blocks extend this list as they confirm fields.
namespace fixture {
constexpr std::uint32_t competition_id = 0x00, home_id = 0x0c, away_id = 0x10, record = 0x14, home = 0x1c, away = 0x20;
constexpr std::uint32_t year = 0x28, day = 0x2a, round = 0x34, day_slot = 0x3f;
constexpr std::uint32_t size = 0x50;
// Block 2 (the file reader resolves these after reading a fixture): +4 indexes the row table, the resolved row goes to +0x18.
constexpr std::uint32_t row_index = 0x04, row = 0x18;
}

// The game's linked list (0x10 bytes; still generated, called through c.call): a 16-bit count at +0, the first node at +4,
// the last at +8, the cursor at +0xc. A node: the item at +0, the next node at +8, the previous at +0xc.
namespace list {
constexpr std::uint32_t count = 0x0, head = 0x4, tail = 0x8, cursor = 0xc, size = 0x10;
constexpr std::uint32_t construct = 0x10738c00;  // (list): empty
constexpr std::uint32_t destroy = 0x10738c20;    // (list, flags): frees the nodes (and the list when flags & 1)
constexpr std::uint32_t clear = 0x10738ca0;      // (list)
constexpr std::uint32_t append = 0x10738d10;     // (list, item, size): a copy of the item at the end; the copy, 0 on failure
constexpr std::uint32_t next = 0x10738e00;       // (list): the cursor's item, the cursor moving forward; 0 at the end
constexpr std::uint32_t previous = 0x10738e30;   // (list): the cursor's item, the cursor moving back
constexpr std::uint32_t remove = 0x10738e60;     // (list, item)
constexpr std::uint32_t unlink = 0x10738f50;     // (list, node)
}

// The competition object a fixture names (fixture::record) and the record it points to (COMP.CPP; inferred from FIX_MAN's reads).
namespace competition_object {
constexpr std::uint32_t record = 0x08;           // the competition's record (competition_record_size bytes)
constexpr std::uint32_t national_record = 0x2c;  // a national competition's record: 0x1048eab0 reads its nation
constexpr std::uint32_t stages = 0x0c;           // word: the array of the stage objects 0..last_stage (block 3c; as comp_detail.hpp)
constexpr std::uint32_t level = 0x18;            // halfword: the competition's level, which a clash compares (+0x15 for a club 0x100c7d00 accepts; inferred)
constexpr std::uint32_t last_stage = 0x30;       // word: the last stage's index, -1 without stages (block 3c)
constexpr std::uint32_t kind = 0x43;             // byte: 1 a league table, 2 a knockout (block 3c; as comp_detail.hpp)
}
namespace competition_record { constexpr std::uint32_t nation = 0x68; }  // word: the competition's nation id (the last word)
// The nation-id cells (as other modules name them) for whose competitions only weekday 6 takes slot 1 (0x1048e760); in every
// other competition weekdays 5 and 6 do.
namespace weekend_nation { constexpr std::int32_t cells[4] = {-0x7a28, -0x7574, -0x7510, -0x7a00}; }
// The national teams' descriptor table (TOC -0x7b44, 34 rows of 0x4c bytes) and the nation records (TOC -0x7b98 cell,
// 0x128 bytes each, by nation id).
namespace national_team {
constexpr std::int32_t rows = -0x7b44, nations = -0x7b98, nation_a = -0x7a10, nation_b = -0x757c;  // the table, the nation records' cell, two nation-id cells
constexpr std::uint32_t row_count = 34, row_size = 0x4c, nation_size = 0x128;
constexpr std::uint32_t row_nation = 0x00;    // word: the nation record the row describes (0 for an unused row)
constexpr std::uint32_t row_byte = 0x14;      // byte the descriptor query returns (inferred)
constexpr std::uint32_t nation_active = 0x120;  // byte of a nation record: nonzero when the nation plays
}
// What the unit calls, still generated or owned by other modules (reached with c.call until each is rewritten).
namespace routine {
constexpr std::uint32_t competition_kind = 0x10451800;  // COMP.CPP (competition object): the kind (a signed byte) of its fixture list
constexpr std::uint32_t allocate = 0x10773520;          // (size): heap block, 0 on failure
constexpr std::uint32_t compare = 0x10778390;           // memcmp(a, b, size)
}

// Block 1b (fix_man_queries.cpp): what the fixture queries read besides block 1a's names.
namespace query {
// More of a fixture: the stadium word, the two side bytes (the home club's, the away club's), the stage byte, and the first of
// the score block's bytes (-1 for a fixture without a result).
namespace fixture_field {
constexpr std::uint32_t stadium = 0x18, home_side = 0x40, away_side = 0x41, stage = 0x42, score = 0x43;
}
// A club record's word +0x2c is the competition record it plays in, whose word +0x74 the national team descriptor rows compare.
constexpr std::uint32_t club_competition_link = 0x2c, link_key = 0x74;
// A national team descriptor row (national_team::row_size bytes) as the neighbour query reads it: a row whose first word is 0 and
// whose second word equals the key adds its byte +0x14 to the kinds.
constexpr std::uint32_t row_first = 0x00, row_second = 0x04;
// The routines the queries call, owned elsewhere.
namespace routine {
constexpr std::uint32_t club_is_national = 0x100c7d00;  // (club record): a signed byte; nonzero puts the club in kinds 0 and 1 only (inferred)
constexpr std::uint32_t club_kind = 0x10451990;         // (club record): the competition kind of the club's league
constexpr std::uint32_t stadium_kind = 0x10451a30;      // (stadium word): the kind a stadium's fixtures are listed under
}
}

// Block 3a (fix_man_clashes.cpp): the clash checks of a new fixture and the scan of one day.
namespace clash {
// More of a fixture (fixture, query::fixture_field): `level` is the byte the clash code takes (its importance, inferred), `score`
// the first byte of the score block (-1: not played).
namespace field { constexpr std::uint32_t stadium = 0x18, level = 0x3a, side_home = 0x40, side_away = 0x41, score = 0x43; }
// A club record: its nation record, a link whose first word names a competition (inferred), and the rating a clash callback is
// asked about above `rating_limit`.
namespace club { constexpr std::uint32_t nation = 0x2c, link = 0x30, rating = 0x1ec; constexpr std::int32_t rating_limit = 5000; }
// The codes the scan leaves through the out word (the caller compares it with a fixture's byte +0x3a); names inferred.
namespace code { constexpr std::int32_t soft = 1, blocked = 0x13, shared_day = 0x14, no_neighbour = 0x15, played = 0x16; }
// The competition object's virtual slot of the clash callback (called through the glue with (object, a, b)).
constexpr std::uint32_t callback_slot = 0x68;
// Bytes of the competition kinds a fixture is looked up under (the caller's sp+0x5c: the original reserves 15).
constexpr std::uint32_t kinds_size = 15;
// TOC slots the checks read (a cell whose word is read through the slot is marked).
namespace cell {
constexpr std::int32_t special_competition = -0x6868;  // word cell: a competition id whose fixtures the scan treats apart
constexpr std::int32_t special_link = -0x7b70;         // word cell: the first word of a club's link naming that competition's group
constexpr std::int32_t hooks = -0x7a64;                // word cell: the object 0x102aed80 / 0x102b9e50 are asked of
constexpr std::int32_t cup_id = -0x7ad8;               // word cell: a cup's competition id
constexpr std::int32_t club_world_cup = -0x6960;       // word cell: a competition id (the club world championship)
constexpr std::int32_t holiday_nation = -0x7a24, rest_nation = -0x7578, summer_nation = -0x7598;  // nation-id cells of three competitions
constexpr std::int32_t calendar_nation = -0x7504;      // nation-id cell: its nation record's days
}
// A date record's DATE.CPP builders and what the scan asks of other modules.
namespace routine {
constexpr std::uint32_t club_is_national = 0x100c7d00;  // (club): a signed byte, nonzero for a national team
constexpr std::uint32_t national_side = 0x100c76c0;     // (nation record): the national team club of the nation
constexpr std::uint32_t club_kind = 0x10451990;         // (club): the kind its league is listed under
constexpr std::uint32_t stadium_kind = 0x10451a30;      // (stadium word): the kind its fixtures are listed under
constexpr std::uint32_t make_date = 0x107156b0;         // (out, day, year): a date record
constexpr std::uint32_t add_days = 0x10717890;          // (out, date, days): a date record
constexpr std::uint32_t date_of = 0x107156f0;           // (out, day, month, year, -1): the date record of that day of the month
constexpr std::uint32_t weekday = 0x10715b20;           // (date): its weekday
constexpr std::uint32_t national_busy = 0x102aed80;     // (hooks, competition record): a signed byte
constexpr std::uint32_t national_free = 0x102b9e50;     // (hooks, fixture): a signed byte, 0 when no national fixture explains the clash
constexpr std::uint32_t absolute = 0x10775540;          // (int): its absolute value
constexpr std::uint32_t glue = 0x10781320;              // indirect call through the descriptor in r12
constexpr std::uint32_t exit_game = 0x1076f7d0;         // (-1)
}
}

// Block 3c (fix_man_daily.cpp): the clash news item, the fixture legs and the news fields the day's pass asks of them.
namespace news_item { constexpr std::uint32_t first_club = 0, second_club = 1, tell_first = 0xe, tell_second = 0xf; }  // NEWS.CPP 0x102cb570's field numbers
namespace leg {  // a record of the global list of fixture legs (toc::legs_list)
constexpr std::uint32_t competition = 0x00;  // word: the competition's id, negative for none
constexpr std::uint32_t stage = 0x04;        // signed byte: the stage index (-1: the competition itself)
constexpr std::uint32_t day = 0x06;          // halfword (signed)
constexpr std::uint32_t word_8 = 0x08, word_c = 0x0c;  // the two words CUP 0x104864d0 takes after the day
}

// Block 3b (fix_man_schedule.cpp): adding a fixture on a day and moving it to a free date.
namespace schedule {
// More of a fixture (fixture, query::fixture_field, clash::field): the second date a flexible fixture may be moved up to (year at
// +0x24, day at +0x26), a halfword reset to -1 on every add, two halfwords the clash news item records, the flag byte (bit 4:
// already moved to the club's preferred weekday; bits 6-7: a mark that exempts the fixture from the national-team callback), the
// two side bytes and the stage byte, and the first competition (0x3a) / "moved" (0x3b) bytes the weekend move tests.
namespace field {
constexpr std::uint32_t stage_group = 0x18, end_year = 0x24, end_day = 0x26, mark = 0x2e, half_30 = 0x30, half_32 = 0x32,
                        half_34 = 0x34, level = 0x3a, unmoved = 0x3b, side_home = 0x40, side_away = 0x41, stage = 0x42,
                        score = 0x43, flags = 0x4f;
constexpr std::uint8_t moved_to_weekday = 0x10;  // bit 4 of `flags`
}
// What the fixture's stage_group word leads to: word +0x10 is a record whose word +0x18 is a nation record, whose byte +0x11c is
// 3 for the nations whose clubs' fixtures leave injury/suspension notes (0x104897a0). Names inferred.
namespace stage { constexpr std::uint32_t link = 0x10, nation = 0x18, nation_kind = 0x11c; constexpr std::uint8_t national = 3; }
// A club record: the two competitions a club's own fixtures are in (words compared with a fixture's competition), the nation
// record, and its preferred weekday byte (-1 for none; 4, 5 and 6 are usable).
namespace club { constexpr std::uint32_t league = 0x30, cup = 0x38, nation = 0x2c, preferred_weekday = 0x23f; }
// A news item for a clash (0xe4 bytes, built by NEWS.CPP 0x102bdf90; its fields are set by index with 0x102cb4b0, read with 0x102cb570).
namespace news {
constexpr std::uint32_t kind = 1, size = 0xe4;
// Field indexes: the fixture (clubs, competition, the two halfwords, date, sides) and the other fixture or its date.
constexpr unsigned home = 0, away = 1, competition = 2, half_32 = 3, half_30 = 4, day = 5, year = 6, other_home = 7, other_away = 8,
                   other_competition = 9, other_half_32 = 10, other_half_30 = 11, other_day = 12, other_year = 13, side_home = 14,
                   side_away = 15;
}
// The game's cells (TOC slots whose word is the address of the global) and the routines of other modules this block calls.
namespace cell {
constexpr std::int32_t press = -0x7a64;           // the object 0x102aed80 / 0x102ac6a0 are asked of
constexpr std::int32_t fixture_rules = -0x7b54;   // the object 0x10494d20 / 0x10494b80 are asked of
constexpr std::int32_t stats_owner = -0x7b34;     // the object 0x104abf40 / 0x104ab450 are asked of
constexpr std::int32_t injuries = -0x7ba0;        // the object 0x1018bb50 notes absences in
constexpr std::int32_t friendly_a = -0x6940, friendly_b = -0x6944;  // two competition ids whose fixtures are not recorded as official
}
namespace routine {
constexpr std::uint32_t weekday = 0x10715b20, make_date = 0x107156b0, default_date = 0x10715880, nearest_weekday = 0x10715a30;
constexpr std::uint32_t add_days = 0x10717890, add_weeks = 0x10717a10, subtract_days = 0x10717b20;
constexpr std::uint32_t last_digit = 0x10464880;      // COMP_UTIL: the competition kind digit of a halfword
constexpr std::uint32_t club_is_national = 0x100c7d00, is_rule_fixture = 0x10494d20, fixture_rules_note = 0x10494b80;
constexpr std::uint32_t stats_blocked = 0x104abf40, stats_add = 0x104ab450, press_busy = 0x102aed80, press_note = 0x102ac6a0;
constexpr std::uint32_t note_absence = 0x1018bb50, memcpy = 0x10739ef0, glue = 0x10781320;
constexpr std::uint32_t news_make = 0x102bdf90, news_set = 0x102cb4b0, news_get = 0x102cb570;
}
}

namespace detail {
using Registers = std::initializer_list<std::pair<unsigned, std::uint32_t>>;
inline std::uint32_t pool(guest::Cpu& c) { return c.toc(toc::pool); }
inline std::uint32_t buffer(guest::Cpu& c) { return c.toc(toc::message); }
inline std::uint32_t flag(guest::Cpu& c) { return c.toc(toc::success); }
inline std::uint8_t list_kinds(guest::Cpu& c) { return c.u8(c.toc(toc::list_kinds)); }
// The list of competition kind `kind` in slot `slot` of day `day` of a season object.
inline std::uint32_t day_list(guest::Cpu& c, std::uint32_t object, std::uint32_t day, std::uint32_t slot, std::int32_t kind) {
    return c.u32(c.u32(object + season::slot(day, slot)) + std::uint32_t(kind) * 4);
}
// The unit's assertion report (line `line` of FIX_MAN.CPP), from the original frame's buffers (`name`, `extension`: their
// offsets there), with the non-volatile registers the original holds there (the report's callees save them: stack bytes
// of the report while it runs). `at` is the address of the original's first call of the report (bl 0x10739890).
inline void assertion(guest::Cpu& c, const guest::Frame& frame, std::uint32_t at, std::uint32_t name, std::uint32_t extension,
                      std::uint32_t line, Registers registers) {
    c.set(registers);
    const auto strings = pool(c);
    guest::report_assertion(c, {at, strings + pool_offset::unit_name, strings + pool_offset::version_format,
                                strings + pool_offset::error, frame.at(std::int32_t(name)), frame.at(std::int32_t(extension)), line});
}
}
}

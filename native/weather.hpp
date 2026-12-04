#pragma once
// WEATHER.CPP (tools/weather_audit.py): the weather of the match days. The unit's object (12 bytes) holds a table of 0x6e-byte regions
// (read from the weather file at set-up by 0x10432710), one 4-byte state per club-or-region slot, and the region count. Each day the states
// drift (0x10433080); a fixture's weather is looked up from its stadium, its home club's stadium or its home club's nation (0x10433410,
// with the month and zone value of 0x104339b0), the pitch code is derived from it and the stadium (0x10434ad0), and the postponement
// decision (0x10433da0) answers 0, a postponement code (5, 6, 9) or 0x12 (the club's finances).
// Native-first (CLAUDE.md, 2026-11-06): native locals, one frame at each entry, the guest ABI at the edge. Dependencies still generated or
// owned by other modules are called through the dispatcher: the pool's refill 0x1077b770, KEY_NATION 0x10191fd0, FINANCE 0x10103510 / 0x100f55b0, the
// file and formatting layers (weather_setup.cpp) and the news and text objects (weather_news.cpp, weather_texts.cpp). All sixteen routines of the unit are C++:
// the match-day five (weather_daily.cpp, weather_fixture.cpp, weather_postpone.cpp), the set-up (weather_setup.cpp: constructor, destructor, the file
// parse), the texts (weather_texts.cpp) and the two news posters (weather_news.cpp).
// Names marked (inferred) come from how the values are used, not from a source of the game.
#include "guest_abi.hpp"
#include <array>

namespace cm::aot::weather {
using guest::Cpu;
// The match-day routines (block 6), in address order.
inline constexpr std::array<std::uint32_t, 5> entries{0x10433080, 0x10433410, 0x104339b0, 0x10433da0, 0x10434ad0};
// The unit's other eleven (block 7): the set-up, the texts and the news.
inline constexpr std::array<std::uint32_t, 11> setup_entries{0x10432540, 0x10432690, 0x10432710, 0x10432d90, 0x10432ea0, 0x10433b80,
                                                            0x10434eb0, 0x10434fd0, 0x10435100, 0x104353f0, 0x10435520};

// The unit's object (the game's global, found at TOC -0x7aac): where the regions and the states are.
namespace object {
inline constexpr std::uint32_t regions = 0x00,   // pointer to `region_count` regions of region::size bytes
    states = 0x04,                               // pointer to the states, 4 bytes (state::size) per slot; the slot count is a global (TOC -0x7558)
    region_count = 0x08;                         // signed word
}
// One region (0x6e bytes): four seasons of 0x13 bytes from +0x1e. A season starts at the day in its first halfword (a day before the
// first season's start belongs to season 3); its bytes are the thresholds that turn a state's byte into a code.
namespace region {
inline constexpr std::uint32_t size = 0x6e, seasons = 0x1e, season_size = 0x13;
inline constexpr unsigned season_count = 4;
// Inside a season (offsets from its start).
inline constexpr std::uint32_t season_start = 0x00,   // signed halfword: the day of the year the season starts
    sky = 0x02,                                       // five signed bytes: the thresholds for the sky code (state byte 2)
    precipitation = 0x07,                             // five signed bytes: the thresholds for the precipitation code (state byte 1)
    temperature = 0x0c;                               // seven signed bytes: the thresholds that choose the temperature's zone (state byte 2)
}
// One state (4 bytes) as the daily drift moves it: bytes 1 and 2 follow it (clamped to 0..100); byte 3 is redrawn (0..2) one day in ten.
namespace state {
inline constexpr std::uint32_t size = 4, unused = 0, precipitation = 1, warmth = 2, wind = 3;
}
// What 0x10433410 writes (four bytes; the match record keeps them at +0xdf8; the unit's text routine 0x10433b80 reads byte 0 as the wind form, 0 none, 1 Breezy .. 4 Gale,
// so "sky" below is the file's W thresholds, the wind): the sky 0..4, the precipitation (0..3 and 5, or 6..9 for
// the frozen forms), the temperature (a signed byte) and the state's byte 3.
namespace result {
inline constexpr std::uint32_t size = 4, sky = 0, precipitation = 1, temperature = 2, wind = 3;
}
// The objects a fixture leads to. A "locator" is what a stadium, or a nation, points at: it names the state's slot and the region.
namespace locator {
inline constexpr std::uint32_t slot = 0x10,      // signed word: the index of the state (4 bytes each)
    region = 0x14,                               // signed word: the index of the region, valid when below the region count
    owner = 0x18;                                // an object whose +0x78 holds another locator (its region is the fallback)
inline constexpr std::uint32_t owner_locator = 0x78;
}
// The fixture row (the game's match row, 0x50 bytes; the match record is made from it).
namespace fixture {
inline constexpr std::uint32_t first = 0x00,     // word read by 0x10434ad0 (the pitch code's salt, with the next three)
    word_0c = 0x0c, word_10 = 0x10,              // words: clubs' ids, the other salts
    competition = 0x14,                          // the fixture's competition: the postponement applies only to its home club's league
    stadium = 0x18,                              // the stadium
    home_club = 0x1c,
    day_year = 0x28, day = 0x2a,                 // halfwords: the date (the year, then the day of the year)
    kind = 0x3a,                                 // signed byte (not read here)
    category = 0x3f;                             // byte: 2 for the matches that can be lost to the club's finances (0x10433da0)
}
// The stadium (inferred).
namespace stadium {
inline constexpr std::uint32_t capacity = 0x04,  // signed word: the thresholds of the postponement draws and of the pitch code
    locator = 0x10,                              // the stadium's locator (0 for none)
    never_postponed = 0x4c,                      // byte: nonzero ends the postponement decision at 0 and the pitch code at 0
    protected_pitch = 0x4d;                      // byte: nonzero makes postponements rarer and the pitch code milder
}
// The home club (inferred).
namespace club {
inline constexpr std::uint32_t nation = 0x2c,    // the club's nation (its +0x78 is a locator)
    league = 0x30,                               // the club's league competition: equal to the fixture's competition for a league match
    stadium = 0x3c,                              // the club's own stadium
    small_club = 0x23d;                          // byte: 1 halves or thirds the postponement chances (the lower clubs' pitches)
}
// A row of the table at TOC -0x7b44 (0x4c bytes per nation, 34 of them), by KEY_NATION's answer: the season's last day in the year.
namespace nation_row {
inline constexpr std::uint32_t size = 0x4c, end_day = 0x3c /* signed halfword */, year = 0x3e /* halfword */;
inline constexpr unsigned count = 34;
}
// The current date cell (TOC -0x7b80): a signed halfword day of the year, then the halfword year.
namespace date {
inline constexpr std::uint32_t day = 0, year = 2;
}

// 0x10433080: the daily drift of every state (the global slot count of them): each of the three bytes moves by half of (its draw below 100,
// signed, plus its own value) and is clamped to 0..100; one day in ten the fourth byte is redrawn below 3. Draws from the pool, in the
// original's order. Leaves no result.
void drift(Cpu&, std::uint32_t object);
// 0x10433410: the weather of `fixture` (null: the current date and no locator) into the four bytes at `out`: the locator is the stadium's, else
// the home club's stadium's, else its nation's; the region its region index names, else the owner's locator's, else the first; the
// season by the fixture's day (or the current day); then the sky, the precipitation and the temperature by the state's bytes against the
// season's thresholds (a missing locator gives 0, 0, the zone-2 value and 0), and the precipitation's frozen forms below zero. Writes nothing when the
// object has no regions. Leaves no result.
void fixture_weather(Cpu&, std::uint32_t object, std::uint32_t out, std::uint32_t fixture);
// 0x104339b0: the temperature value of zone `zone` (a signed byte; 0..6 have an arm, any other gives -100) for the day: the fixture's day
// (the unsigned halfword at +0x2a; the current day when the fixture is null) times the zone, taken modulo the zone's modulus and offset; then,
// when the fixture's byte +0x3f is 2, below 10 minus 2 and from 10 four fifths of it (truncated). Reads the fixture's byte +0x3f even when
// the fixture is null (address 0x3f).
std::int32_t zone_temperature(Cpu&, std::int8_t zone, std::uint32_t fixture);
// 0x10433da0: the postponement decision for `fixture` of the match day: 0 (play), 5, 6 or 9 (the weather's codes) or 0x12 (the club's
// finances). Returns the code.
std::uint32_t postponement(Cpu&, std::uint32_t object, std::uint32_t fixture);
// 0x10434ad0: the pitch/condition code of `fixture` from its weather (the four bytes at `weather`): 0 for a null fixture or a stadium that is
// never postponed, else 0, 1, 2, 4, 8, 0x10, 0x20 or 0x40 by the weather's precipitation and temperature, the stadium's protection and size
// and a draw-free salt (the fixture's words and day modulo 20). Returns the code.
std::uint32_t pitch_code(Cpu&, std::uint32_t object, std::uint32_t weather, std::uint32_t fixture);

// ---- the unit's set-up (weather_setup.cpp) --------------------------------------------------------------------------------------------
// The weather file (CM3_DATA/weather.cfg, read by lines): the region count, then per region a line "id name" and four season lines "NAME: day, W.. x5,
// P.. x5, H.. x7" (the sscanf formats are the unit's text pool's). The parse of a season line writes a region's season: the day as a halfword, then the
// seventeen threshold bytes.
// 0x10432540: the constructor: looks the file up through the file-spec glue (an "insert the CD" dialog until it is found: the name is two pascal strings of the
// unit's pool interleaved, built on the frame the way the original does, so the walk over the second string reads the stack's leftover past it), clears the
// object's three words and loads. Returns the object.
std::uint32_t construct(Cpu&, std::uint32_t object);
// 0x10432690: the destructor: frees the regions and the states (when set) and, for `deleting` above zero (a halfword), the object itself. Returns the object.
std::uint32_t destroy(Cpu&, std::uint32_t object, std::uint32_t deleting);
// 0x10432710: opens the file, reads the count, allocates the regions (0x6e bytes each) and the states (4 per slot), parses the regions and draws the initial states
// from the pool (bytes 0-2: half of two draws below 100, byte 3: a draw modulo 3). A failure reports through the assertion and exits (the game's exit).
void load(Cpu&, std::uint32_t object);
// 0x10432d90: reads a region line (an id and a name) and its four season lines into `region`; 1 when every line parsed, else 0.
std::uint32_t parse_region(Cpu&, std::uint32_t object, std::uint32_t file, std::uint32_t region);
// 0x10432ea0: reads a season line into `season` (day halfword, then 5 + 5 + 7 bytes); 1 on success, 0 on a missing line or a short parse; a null file reports an assertion.
std::uint32_t parse_season(Cpu&, std::uint32_t object, std::uint32_t file, std::uint32_t season);

// ---- the texts (weather_texts.cpp) ----------------------------------------------------------------------------------------------------
// 0x10433b80: the weather of the four bytes at `weather` as text into `out`: the first byte's wind form (0 none, 1..4 Breezy..Gale, other: "Invalid Wind: %d" into a
// scratch buffer the later test of the wind text does not see), the second's precipitation form (a jump table of ten; the first is "Dry" only when no wind
// text came), the third's temperature; joined by ", " (the wind text empty: precipitation and temperature; the precipitation text empty: wind and temperature).
void weather_text(Cpu&, std::uint32_t self, std::uint32_t out, std::uint32_t weather);
// 0x10434eb0: the pitch condition's text for the code (0 Normal<..>, 1 Muddy, 2 Damp, 4 Dry, 8, 0x10, 0x20, 0x40, other as 0).
void condition_text(Cpu&, std::uint32_t self, std::uint32_t out, std::int8_t code);
// 0x10435100 and 0x10435520: the text of a news item (the first four fields name two clubs, a player and the kind's bits) into the shared buffer and the text
// object `gui`: with `flag` zero the first text; otherwise the one the item's bits (4, 8, 0x10 in one routine's order, 0x10, 4, 8 in the other's) choose, then both
// clubs' names are appended.
void news_text_a(Cpu&, std::uint32_t self, std::uint32_t item, std::int8_t flag, std::uint32_t gui);
void news_text_b(Cpu&, std::uint32_t self, std::uint32_t item, std::int8_t flag, std::uint32_t gui);

// ---- the news (weather_news.cpp) ------------------------------------------------------------------------------------------------------
// 0x10434fd0 and 0x104353f0: file a news item of kind 2 (a match postponed) or 0x2a for the fixture's two clubs, with the competition and the reason's code, once
// the current date is at or past the news' start date (a constant of the program). No fixture: nothing.
// `reason` is the argument register as it stands (the item's field takes its low byte, sign-extended).
void post_postponement(Cpu&, std::uint32_t self, std::uint32_t fixture, std::uint32_t reason);
void post_postponement_alt(Cpu&, std::uint32_t self, std::uint32_t fixture, std::uint32_t reason);
}

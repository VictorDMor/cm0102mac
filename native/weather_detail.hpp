#pragma once
// WEATHER.CPP: what the unit's C++ files share. The unit's TOC cells, the callees it dispatches and the pooled generator as the unit inlines it.
#include "guest_abi.hpp"
#include "weather.hpp"

namespace cm::aot::weather::detail {
using guest::Cpu;
namespace toc {
inline constexpr std::int32_t rng_salt = -0x7b90, rng_start = -0x7b8c, rng_end = -0x7b88, rng_cursor = -0x7b84,  // the pool's cells
    doubles = -0x4a9c,           // the unit's doubles: 0.5 (+0), the integer bias 2^52 + 2^31 (+8), 0.8 (+0x18)
    zone_table = -0x4aa0,        // 0x104339b0's seven-word jump table (tools/weather_audit.py pins it)
    slot_count = -0x7558,        // a cell holding the address of the number of states
    nations = -0x7b44,           // the nation table (nation_row::size bytes each)
    date = -0x7b80,              // the current date: a pointer to {day, year}
    finance = -0x7ab8,           // a cell holding the address of the finance object's pointer
    strings = -0x4a98,           // the unit's text pool (the texts below, the file name, the assertion's strings)
    name_first = -0x4a94, name_second = -0x4a90,  // the two pascal strings the constructor interleaves into the file's name
    message_buffer = -0x7ba8, success_flag = -0x7bac,  // the assertion report's buffer and the shared success flag
    news = -0x7bf0,              // a cell holding the address of the news manager's pointer
    news_start = -0x7a9c,        // the date the news start at: {halfword day, halfword year, 4 more bytes}
    clubs = -0x7be8,             // a cell holding the address of the clubs' pointer (0x248 bytes each)
    players = -0x7bbc,           // a cell holding the address of the pointer to the list of 0x6c-byte records
    text_buffer = -0x7bb8;       // the shared text buffer the news texts are formatted into
}
// The unit's text pool (offsets from the pool's address).
namespace text {
inline constexpr std::uint32_t directory = 0x37, file_name = 0x40, mode_read = 0x4c, source_file = 0x4e, format = 0x5a, title = 0x67,
    count_format = 0x6d, region_format = 0x71, season_format = 0x78, empty = 0xd3, breezy = 0xd4, gusty = 0xdb, strong = 0xe1, gale = 0xed,
    invalid_wind = 0xf2, dry = 0x103, wet = 0x107, drizzle = 0x10b, downpour = 0x113, shower = 0x11c, light_snow = 0x123, heavy_snow = 0x12e,
    sleet = 0x139, hail = 0x13f, invalid_precipitation = 0x144, temperature = 0x16b, three_parts = 0x187, two_parts = 0x192,
    normal = 0x199, muddy = 0x1c0, damp = 0x1c6, water_logged = 0x1cb, frozen = 0x1d8, snowy = 0x1df, hard = 0x1e5,
    insert_title = 0x00, insert_message = 0x0a;
}
namespace routine {
inline constexpr std::uint32_t refill = 0x1077b770, fixture_weather = 0x10433410, zone_temperature = 0x104339b0, key_nation = 0x10191fd0,
    finance_object = 0x10103510, finance_check = 0x100f55b0,
    // The file and library layers the set-up calls.
    folder_path = 0x10746280, open_file = 0x10739de0, read_line = 0x10746f80, scan = 0x1077dad0, allocate = 0x10775130, release = 0x10775170,
    close = 0x107766f0, delete_object = 0x107735a0, exit = 0x1076f7d0, make_file_spec = 0x1077fee0, copy_string = 0x10727890,
    dialog = 0x10769b60, string_copy = 0x1077dbf0, format = 0x1077b720,
    // The news objects: the item's start, its field setter and getter, the filing under a club; the text object's append routines.
    news_start = 0x102bdf90, news_set = 0x102cb4b0, news_file = 0x102cc140, news_get = 0x102cb570, text_set = 0x1074b830, text_add = 0x1074bab0;
}

// The pooled generator as this unit inlines it: the cursor (a cell holding the address of the next sample) moves two bytes; past the pool's
// last sample it returns to the first and the salt is renewed from the generator (its low 16 bits). A draw is the sample halfword plus the
// salt; the routines test it for divisibility or take it modulo a bound.
struct Pool {
    Cpu& c;
    std::uint32_t salt, start, end, cursor;
    explicit Pool(Cpu& cpu)
        : c(cpu), salt(cpu.toc(toc::rng_salt)), start(cpu.toc(toc::rng_start)), end(cpu.toc(toc::rng_end)), cursor(cpu.toc(toc::rng_cursor)) {}
    // `back` is the address after the original's `bl 0x1077b770` of this site (the callee saves it); `hold` runs just before the call and
    // puts the registers the original holds there in place.
    template <class Hold> void advance(std::uint32_t back, Hold&& hold) const {
        const auto next = c.u32(cursor) + 2;
        c.put32(cursor, next);
        if (next > c.u32(end)) {
            c.put32(cursor, start);
            hold();
            c.call(routine::refill, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
    }
    void advance(std::uint32_t back) const { advance(back, [] {}); }
    // The sample at the cursor plus the salt (a signed word: the sum of a halfword and a word, wrapping).
    std::int32_t sum() const { return std::int32_t(std::uint32_t(c.u16(c.u32(cursor))) + c.u32(salt)); }
    // Whether the draw is a multiple of `divisor` (the original's multiply-and-subtract, or the shifted form for a power of two, both exact
    // for a signed sum).
    bool divisible(std::int32_t divisor) const { return sum() % divisor == 0; }
};

// The report every assertion site makes (guest_abi.hpp report_assertion): `at` is the site's first call, `name` and `extension` the frame offsets of its two
// buffers.
inline void report(Cpu& c, const guest::Frame& frame, std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
    const auto pool = c.toc(toc::strings);
    guest::report_assertion(c, {at, pool + text::source_file, pool + text::format, pool + text::title, frame.at(name), frame.at(extension), line});
}
}

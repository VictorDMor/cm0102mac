// WEATHER.CPP, the texts: 0x10433b80 (the weather as text), 0x10434eb0 (the pitch condition's text), and the two news item texts 0x10435100 and 0x10435520,
// native-first.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP`): no capture of ref-week reaches any of these four routines (the screens and the news
// delegates run them), so the contract here comes from no capture. Each frame keeps the original's size and save image, so the callees (the library's copy and
// format routines, the text object) fall where the original's do. The texts are guest buffers at the original's frame offsets because the callees write them
// and the routine reads them back: the weather text keeps its wind (sp+0x420), precipitation (sp+0x22c) and scratch (sp+0x38) buffers, and tests the wind
// text's first byte also when no arm of the first switch wrote it (an invalid wind byte: the leftover stack there is read where the original reads it). The
// varargs the library's copy reads past r10 are the stack words at sp+0x38.. of the news texts, written where the callee reads them. Every other local is native.
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_values.hpp"

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;

// The news items' fields come from the news item's getter 0x102cb570 (item, n); the texts take the clubs' and the players' records.
namespace record {
inline constexpr std::uint32_t club_size = 0x248, player_size = 0x6c;
inline constexpr std::uint32_t club_name_short = 0x1ee,   // the club's name (a string; the item's second text form)
    club_name_long = 0x221,                               // the club's other name (a string)
    club_flag_short = 0x242, club_flag_long = 0x23b;      // signed bytes that go with each name
inline constexpr std::uint32_t player_text = 0x1a, player_flag = 0x6a;
inline constexpr std::uint32_t append_length = 0x7d5;     // the second argument the text object's append takes after each club's name
}

// What differs between the two news texts: where the original keeps each value (the registers the callees save), the return address of each call and the
// order of the item's bit tests (the first routine tests 4, 8, 0x10 and prints nothing for none; the second 0x10, 4, 8 and a replay text for none).
struct NewsTextLayout {
    std::uint32_t entry;
    unsigned clubs, pool, gui, buffer;           // the registers holding the clubs' cell, the pool, the text object and the shared buffer
    unsigned zero_first, zero_second, flag_first, flag_second;  // where the item's fields 0 and 1 are kept (flag zero, flag set)
    std::uint32_t zero_gets[3], flag_gets[4];    // the return addresses of the item's getter
    std::uint32_t zero_format, zero_format_back, zero_text_back;
    struct Choice { std::uint32_t mask, format, back; };
    Choice choices[4];                           // in the original's order; a mask of 0 is the unconditional last one, a format of 0 nothing
    std::uint32_t text_back, add_first_back, add_second_back;
};
constexpr NewsTextLayout layout_a{0x10435100, 26, 27, 30, 31, 28, 25, 28, 29,
                                  {0x1043513c, 0x1043514c, 0x1043515c}, {0x104351e8, 0x104351f8, 0x10435208, 0x10435218},
                                  0x20a, 0x104351cc, 0x104351d8,
                                  {{4, 0x299, 0x10435294}, {8, 0x352, 0x10435310}, {0x10, 0x414, 0x1043538c}, {0, 0, 0}},
                                  0x10435398, 0x104353b4, 0x104353d0};
constexpr NewsTextLayout layout_b{0x10435520, 28, 29, 31, 30, 26, 25, 26, 27,
                                  {0x1043555c, 0x1043556c, 0x1043557c}, {0x10435608, 0x10435618, 0x10435628, 0x10435638},
                                  0x4d5, 0x104355ec, 0x104355f8,
                                  {{0x10, 0x564, 0x104356b4}, {4, 0x635, 0x10435730}, {8, 0x706, 0x104357ac}, {0, 0x7d9, 0x10435820}},
                                  0x1043582c, 0x10435848, 0x10435864};

void news_text(Cpu& c, const NewsTextLayout& l, std::uint32_t item, std::int8_t flag, std::uint32_t text_object) {
    Frame frame(c, l.entry, 0x70, {.first_gpr = 23});
    const auto buffer = c.toc(toc::text_buffer);
    const auto players_cell = c.toc(toc::players);
    const auto clubs_cell = c.toc(toc::clubs);
    const auto pool = c.toc(toc::strings);
    c.set({{23, item}, {24, players_cell}, {l.clubs, clubs_cell}, {l.pool, pool}, {l.gui, text_object}, {l.buffer, buffer}});
    const auto get = [&](std::uint32_t n, std::uint32_t back) {
        c.set({{3, item}, {4, n}});
        c.call(routine::news_get, back);
        return c.r(3);
    };
    const auto clubs = [&] { return c.u32(clubs_cell); };
    const auto players = [&] { return c.u32(players_cell); };
    const auto signed_byte = [&](std::uint32_t at) { return std::uint32_t(std::int32_t(c.i8(at))); };
    const auto set_text = [&](std::uint32_t back) {
        c.set({{3, text_object}, {4, buffer}});
        c.call(routine::text_set, back);
    };
    if (flag == 0) {
        const auto first = get(0, l.zero_gets[0]);
        c.set(l.zero_first, first);
        const auto second = get(1, l.zero_gets[1]);
        c.set(l.zero_second, second);
        const auto third = get(2, l.zero_gets[2]);
        const auto player = players() + third * record::player_size;
        const auto base = clubs();
        const auto flag_c = signed_byte(player + record::player_flag);
        const auto flag_b = signed_byte(base + second * record::club_size + record::club_flag_long);
        const auto flag_a = signed_byte(base + first * record::club_size + record::club_flag_long);
        c.put32(frame.at(0x38), base + first * record::club_size + record::club_name_long);
        c.put32(frame.at(0x3c), base + second * record::club_size + record::club_name_long);
        c.put32(frame.at(0x40), player + record::player_text);
        c.set({{3, buffer}, {4, pool + l.zero_format}, {5, flag_a}, {6, flag_a}, {7, flag_b}, {8, flag_b}, {9, flag_c}, {10, flag_c}});
        c.call(routine::copy_string, l.zero_format_back);
        set_text(l.zero_text_back);
        return;
    }
    const auto first = get(0, l.flag_gets[0]);
    c.set(l.flag_first, first);
    const auto second = get(1, l.flag_gets[1]);
    c.set(l.flag_second, second);
    const auto third = get(2, l.flag_gets[2]);
    c.set(25, third);
    const auto bits = std::int8_t(get(3, l.flag_gets[3]));
    c.set(3, std::uint32_t(std::int32_t(bits)));
    for (const auto& choice : l.choices) {
        if (choice.mask != 0 && (bits & choice.mask) == 0) continue;
        if (choice.format == 0) break;
        const auto base = clubs();
        const auto player = players() + third * record::player_size;
        const auto flag_c = signed_byte(player + record::player_flag);
        const auto flag_b = signed_byte(base + second * record::club_size + record::club_flag_short);
        const auto flag_a = signed_byte(base + first * record::club_size + record::club_flag_short);
        c.put32(frame.at(0x38), player + record::player_text);
        c.put32(frame.at(0x3c), base + first * record::club_size + record::club_name_short);
        c.put32(frame.at(0x40), base + second * record::club_size + record::club_name_short);
        c.set({{3, buffer}, {4, pool + choice.format}, {5, flag_c}, {6, flag_c}, {7, flag_a}, {8, flag_a}, {9, flag_b}, {10, flag_b}});
        c.call(routine::copy_string, choice.back);
        break;
    }
    set_text(l.text_back);
    // Both clubs' names, appended.
    // (r6 holds the club's record, of which r4 is the name's address.)
    c.set({{3, text_object}, {6, clubs() + first * record::club_size}, {4, clubs() + first * record::club_size + record::club_name_short}, {5, record::append_length}});
    c.call(routine::text_add, l.add_first_back);
    c.set({{3, text_object}, {6, clubs() + second * record::club_size}, {4, clubs() + second * record::club_size + record::club_name_short}, {5, record::append_length}});
    c.call(routine::text_add, l.add_second_back);
}
}

// ---- 0x10433b80 ---------------------------------------------------------------------------------------------------------------------
void weather_text(Cpu& c, std::uint32_t, std::uint32_t out, std::uint32_t weather) {
    Frame frame(c, 0x10433b80, 0x630, {.first_gpr = 29});
    const auto pool = c.toc(toc::strings);                         // r31
    c.set({{31, pool}, {30, weather}, {29, out}});
    const auto wind = frame.at(0x420), precipitation = frame.at(0x22c), scratch = frame.at(0x38);
    const auto kind = std::uint32_t(std::int32_t(std::int8_t(c.u8(weather))));
    c.set(5, kind);
    // The wind: 0 is no text (the library's copy of the empty string), 1..4 are the four forms; another byte writes "Invalid Wind" into the scratch buffer and leaves
    // the wind buffer as it lay.
    const auto text = [&](std::uint32_t buffer, std::uint32_t offset, std::uint32_t back) {
        c.set({{3, buffer}, {4, pool + offset}});
        c.call(routine::copy_string, back);
    };
    switch (std::int32_t(kind)) {
    case 0: c.set({{3, wind}, {4, pool + text::empty}}); c.call(routine::string_copy, 0x10433be4); break;
    case 1: text(wind, text::breezy, 0x10433bf4); break;
    case 2: text(wind, text::gusty, 0x10433c04); break;
    case 3: text(wind, text::strong, 0x10433c14); break;
    case 4: text(wind, text::gale, 0x10433c24); break;
    default: c.set({{3, scratch}, {4, pool + text::invalid_wind}}); c.call(routine::format, 0x10433c34); break;
    }
    // The precipitation by the second byte (a jump table of ten; the unsigned compare sends a negative byte to the default).
    const auto form = std::uint32_t(std::int32_t(std::int8_t(c.u8(weather + 1))));
    c.set(5, form);
    const auto invalid = [&] {
        c.set({{3, precipitation}, {4, pool + text::invalid_precipitation}});
        c.call(routine::format, 0x10433d10);
    };
    if (form > 9) invalid();
    else switch (form) {
    case 0:
        // "Dry" only when there is no wind text.
        if (c.i8(wind) == 0) text(precipitation, text::dry, 0x10433c70);
        else { c.set({{3, precipitation}, {4, pool + text::empty}}); c.call(routine::string_copy, 0x10433c80); }
        break;
    case 1: text(precipitation, text::wet, 0x10433c90); break;
    case 2: text(precipitation, text::drizzle, 0x10433ca0); break;
    case 3: text(precipitation, text::shower, 0x10433cc0); break;
    case 5: text(precipitation, text::downpour, 0x10433cb0); break;
    case 6: text(precipitation, text::sleet, 0x10433cf0); break;
    case 7: text(precipitation, text::hail, 0x10433d00); break;
    case 8: text(precipitation, text::light_snow, 0x10433cd0); break;
    case 9: text(precipitation, text::heavy_snow, 0x10433ce0); break;
    default: invalid(); break;
    }
    // The temperature into the scratch buffer.
    const auto degrees = std::uint32_t(std::int32_t(std::int8_t(c.u8(weather + 2))));
    c.set({{3, scratch}, {4, pool + text::temperature}, {5, degrees}});
    c.call(routine::copy_string, 0x10433d24);
    // Join what there is.
    if (c.i8(wind) != 0) {
        if (c.i8(precipitation) != 0) {
            c.set({{3, out}, {4, pool + text::three_parts}, {5, wind}, {6, precipitation}, {7, scratch}});
            c.call(routine::format, 0x10433d54);
        } else {
            c.set({{3, out}, {4, pool + text::two_parts}, {5, wind}, {6, scratch}});
            c.call(routine::format, 0x10433d6c);
        }
    } else {
        c.set({{3, out}, {4, pool + text::two_parts}, {5, precipitation}, {6, scratch}});
        c.call(routine::format, 0x10433d84);
    }
}

// ---- 0x10434eb0 ---------------------------------------------------------------------------------------------------------------------
void condition_text(Cpu& c, std::uint32_t, std::uint32_t out, std::int8_t code) {
    Frame frame(c, 0x10434eb0, 0x40, {});
    const auto pool = c.toc(toc::strings);                         // r5 from here
    c.set(5, pool);
    // Each arm copies one text; the "Normal" and "Hard" forms (and any other code, which takes the first) pass an empty string for the %s the text holds.
    const auto copy = [&](std::uint32_t offset, std::uint32_t back, bool with_empty) {
        c.set({{3, out}, {4, pool + offset}});
        if (with_empty) c.set(5, pool + text::empty);
        c.call(routine::copy_string, back);
    };
    switch (code) {
    case 8: copy(text::water_logged, 0x10434f6c, false); break;
    case 2: copy(text::damp, 0x10434f4c, false); break;
    case 0: copy(text::normal, 0x10434f2c, true); break;
    case 1: copy(text::muddy, 0x10434f3c, false); break;
    case 4: copy(text::dry, 0x10434f5c, false); break;
    case 0x20: copy(text::snowy, 0x10434f8c, false); break;
    case 0x10: copy(text::frozen, 0x10434f7c, false); break;
    case 0x40: copy(text::hard, 0x10434fa0, true); break;
    default: copy(text::normal, 0x10434fb4, true); break;
    }
}

// ---- 0x10435100 and 0x10435520 ------------------------------------------------------------------------------------------------------
void news_text_a(Cpu& c, std::uint32_t, std::uint32_t item, std::int8_t flag, std::uint32_t gui) { news_text(c, layout_a, item, flag, gui); }
void news_text_b(Cpu& c, std::uint32_t, std::uint32_t item, std::int8_t flag, std::uint32_t gui) { news_text(c, layout_b, item, flag, gui); }
}

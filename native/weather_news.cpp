// WEATHER.CPP, the postponement news: 0x10434fd0 (kind 2) and its twin 0x104353f0 (kind 0x2a), native-first. The two listings are the same code 0x420 bytes
// apart but for the kind, so one body serves both.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP`): no capture of ref-week reaches either routine (the match day's postponement path is
// never taken there), so the contract here comes from no capture. The frame keeps the original's size (0x140) and save image, and the news item is the
// guest buffer the news object's routines write through, at the original's sp+0x40 (0xf4 bytes: what the item's start leaves in it is what its filing copies);
// the copy of the start date the original makes at sp+0x38 is native. The registers the callees save and the imports observe (r29-r31) are set as the original
// has them.
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_values.hpp"

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;

// The fixture's fields the item takes: the competition, and the two clubs (each a pointer to an object whose first word identifies it).
namespace news_fixture {
inline constexpr std::uint32_t competition = 0x14, home_club = 0x1c, away_club = 0x20;
}

void post(Cpu& c, std::uint32_t entry, std::uint32_t kind, std::uint32_t fixture, std::uint32_t reason) {
    Frame frame(c, entry, 0x140, {.first_gpr = 29});
    const auto shift = entry - 0x10434fd0;   // the twin's addresses are the first's plus this
    const auto news = c.toc(toc::news);      // r31: the cell holding the news manager's pointer
    const auto date = c.toc(toc::date);      // r6
    c.set({{31, news}, {30, reason}, {6, date}, {29, fixture}});
    if (fixture == 0) return;
    // Nothing is filed before the start date: its year after the current one, or the same year and its day after the current day.
    const auto start = c.toc(toc::news_start);
    const auto year = c.u16(date + 2);
    c.set({{4, start}, {5, year}});
    const auto start_year = c.u16(start + 2);
    bool not_yet;
    if (start_year > year) not_yet = true;
    else if (start_year < year) not_yet = false;
    else not_yet = c.i16(start) > c.i16(date);
    if (not_yet) return;
    const auto item = frame.at(0x40);
    const auto set = [&](std::uint32_t field, std::uint32_t value, std::uint32_t back) {
        c.set({{5, value}, {3, item}, {4, field}});
        c.call(routine::news_set, back + shift);
    };
    c.set({{3, item}, {4, kind}, {5, 0}});
    c.call(routine::news_start, 0x1043506c + shift);
    set(0, c.u32(c.u32(fixture + news_fixture::home_club)), 0x10435080);
    set(1, c.u32(c.u32(fixture + news_fixture::away_club)), 0x10435094);
    set(2, c.u32(c.u32(fixture + news_fixture::competition)), 0x104350a8);
    set(3, std::uint32_t(std::int32_t(std::int8_t(reason))), 0x104350b8);
    c.set({{3, c.u32(news)}, {4, item}, {5, c.u32(fixture + news_fixture::home_club)}});
    c.call(routine::news_file, 0x104350c8 + shift);
    c.set({{3, c.u32(news)}, {4, item}, {5, c.u32(fixture + news_fixture::away_club)}});
    c.call(routine::news_file, 0x104350d8 + shift);
}
}

void post_postponement(Cpu& c, std::uint32_t, std::uint32_t fixture, std::uint32_t reason) { post(c, 0x10434fd0, 2, fixture, reason); }
void post_postponement_alt(Cpu& c, std::uint32_t, std::uint32_t fixture, std::uint32_t reason) { post(c, 0x104353f0, 0x2a, fixture, reason); }
}

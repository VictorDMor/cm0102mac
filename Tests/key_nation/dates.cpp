#include "fixture.hpp"
#include "compat/key_nation/dates.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word dates_entry = 0x101929b0, first_date = fixture + 0x1f01, last_date = fixture + 0x1f0d;
constexpr Word initialize = 0x10715880, ordinal = 0x107156b0;
Word date_reply(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    require(target == initialize || target == ordinal, "Expected date service");
    const auto result = c.r(3);
    c.put16(result, target == initialize ? 40 : c.r(4));
    c.put16(result + 2, target == initialize ? 1972 : c.r(5));
    c.put8(result + 4, target == initialize ? 1 : 0xf2);
    return result;
}
auto dates(unsigned i, int start, int finish, int now, Word year, unsigned outputs) {
    auto s = input(dates_entry);
    guest::Cpu c(*s);
    c.set({{4, outputs & 1 ? first_date : 0}, {5, outputs & 2 ? last_date : 0}});
    c.put16(today, now);
    c.put16(today + 2, year);
    c.put32(row(i), nation);
    c.put16(row(i) + 0x2c, start);
    c.put16(row(i) + 0x3c, finish);
    c.put16(row(i) + 0x3e, year + 2);
    c.put8(row(i) + 0x40, 0xee);
    c.put16(row(i) + 0x44, 15);
    c.put8(row(i) + 0x46, 1);
    c.put16(row(i) + 0x48, 0xee55);
    c.put16(row(i) + 0x4a, 0xf123);
    c.put32(club + 0x14, 1);
    c.put32(first_date + 4, 0x82345678);
    c.put32(last_date + 4, 0x83abcdef);
    return s;
}
struct Example {
    int start, end, day;
    bool active;
    int begin_year, end_year;
};
constexpr Example cases[] = {{250, 60, 251, true, 0, 1},  {250, 60, 59, true, -1, 0},  {250, 60, 250, false, 0, 0},
                             {250, 60, 60, false, 0, 0},  {250, 60, 150, false, 0, 0}, {60, 250, 59, false, 0, 0},
                             {60, 250, 60, true, 0, 0},   {60, 250, 250, true, 0, 0},  {60, 250, 251, true, 1, 1},
                             {100, 100, 100, true, 0, 0}, {-42, 13, -41, true, 0, 0}};
void bounds() {
    for (const auto& ex : cases) {
        for (unsigned mask = 0; mask != 4; ++mask) {
            for (Word year : {0u, 2001u, 65535u}) {
                auto s = dates(31, ex.start, ex.end, ex.day, year, mask);
                auto out = suite.compare(*s, owner::club_dates,
                                         {.reply = date_reply, .mutation = true, .repeat_unobserved = true});
                guest::Cpu c(*out);
                require(c.r(3) == ex.active, "Window membership");
                if (mask & 1)
                    require(c.i16(first_date) == ex.start &&
                                c.u16(first_date + 2) == std::uint16_t(year + ex.begin_year) &&
                                c.u32(first_date + 4) == 0xf2345678,
                            "Opening date and width");
                else
                    require(c.u32(first_date + 4) == 0x82345678, "Unexpected opening date");
                if (mask & 2)
                    require(c.i16(last_date) == ex.end && c.u16(last_date + 2) == std::uint16_t(year + ex.end_year) &&
                                c.u32(last_date + 4) == 0xf2abcdef,
                            "Closing date and width");
                else
                    require(c.u32(last_date + 4) == 0x83abcdef, "Unexpected closing date");
            }
        }
    }
}
} // namespace
void check_dates() {
    bounds();
    scan_limits(*dates(33, 77, 128, 110, 2003, 0), owner::club_dates, date_reply, 0x101929fc, 3, 5);
    constexpr Word scratch = stack - 0xc0 + 0x98;
    for (Word league : {0u, UINT32_MAX})
        for (Word month : {0u, 2u, 3u, 4u, 5u, 6u, 255u}) {
            auto s = dates(0, 252, 57, 1, 2001, 3);
            guest::Cpu c(*s);
            c.put32(club + 0x14, league);
            c.put8(row(0) + 0x46, month);
            auto out = suite.compare(*s, owner::club_dates,
                                     {.reply = date_reply, .mutation = true, .repeat_unobserved = true});
            guest::Cpu final(*out);
            const bool april = league != UINT32_MAX && month >= 3 && month <= 5;
            require(final.u16(scratch + 8) == (april ? 30u : 15u) && final.u8(scratch + 10) == (april ? 4u : month) &&
                        final.i16(last_date) == 57,
                    "Month override and ordinal");
        }
    for (Word selected : {0u, nation + 4, nation - 4}) {
        auto s = dates(3, 77, 128, 110, 2003, 3);
        guest::Cpu(*s).put32(club + 0x2c, selected);
        guest::Cpu(*s).put32(row(33), nation);
        auto out =
            suite.compare(*s, owner::club_dates, {.reply = date_reply, .mutation = true, .repeat_unobserved = true});
        require(out->memory.read<2>(first_date) == 77 && out->memory.read<2>(last_date) == 40,
                "Default ordinal and fallback row");
    }
    for (const auto& ex : cases) {
        auto s = dates(33, ex.start, ex.end, ex.day, 1999, 3);
        for (unsigned n = 1; n <= 3; ++n) suite.compare(*s, owner::club_dates, {.reply = date_reply, .stop_at = n});
        for (auto at : {today, first_date, last_date, scratch, scratch + 1, stack - 0xc0 + 0x7e}) {
            guest::Cpu(*s).set(4, at);
            suite.compare(*s, owner::club_dates, {.reply = date_reply, .mutation = true, .repeat_unobserved = true});
        }
    }
    auto s = dates(33, 266, 92, 33, 1999, 3);
    auto out =
        suite.compare(*s, owner::club_dates, {.reply = date_reply, .change = replace_at(row(7), row(8), nation)});
    require(out->memory.read<2>(first_date) == 0, "Search observes newly populated row");
    guest::Cpu(*s).set(4, invalid);
    suite.compare(*s, owner::club_dates, {.reply = date_reply, .fault = true, .repeat_unobserved = true});
    guest::Cpu(*s).set({{4, first_date}, {5, invalid}});
    suite.compare(*s, owner::club_dates, {.reply = date_reply, .fault = true, .repeat_unobserved = true});
}
} // namespace cm::checks::nations

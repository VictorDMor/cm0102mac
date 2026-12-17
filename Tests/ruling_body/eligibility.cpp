#include "fixture.hpp"
#include "compat/ruling_body/eligibility.hpp"

namespace cm::checks::rulebooks {
namespace {
constexpr Word game = fixture + 0x1540, home = club, away = club + 0x90, registry = fixture + 0x3600;
constexpr Word candidates = fixture + 0x3900, width = 0x58;
struct Query {
    int index = 1;
    Word rows = bookings;
    int id = 0;
    Word general = 0x100, flags = 0;
    int day = 96, year = 2001;
    int games = 2, served = 1, position = 1, days = -1;
    bool fixture_known = false;
    int when = 101, season = 2001, elapsed = 5;
    int side = 0;
    bool outside = false, empty = false, move = false;

    auto setup() const {
        auto s = input(0x105bc600);
        guest::Cpu c(*s);
        c.set({{5, general}, {6, Word(position)}, {7, fixture_known ? game : 0}});
        c.put32(book + 12, rows);
        c.put16(bookings + 16 + 6, Word(id));
        c.put16(bookings + 0x100 + 16 + 6, 0xffff);
        c.put8(bans, Word(games));
        c.put8(bans + 1, Word(served));
        c.put16(bans + 2, Word(days));
        c.put16(bans + 4, Word(day));
        c.put16(bans + 6, Word(year));
        c.put8(bans + 0x14, flags);
        c.put32(game, outside ? ~0u : 0);
        c.put32(person + 0x24, side == 0 ? home : 0);
        c.put32(person + 0x20, side == 1 ? home : 0);
        c.put32(game + 0x1c, home);
        c.put32(game + 0x20, away);
        c.put32(home, 73);
        c.put32(away, 93);
        c.put8(game + 0x40, 0);
        c.put8(game + 0x41, 0x80);
        c.put16(game + 0x28, Word(season));
        c.put16(game + 0x2a, Word(when));
        c.put32(toc - 0x7a60, staff);
        c.put32(staff, staff + 4);
        c.put32(toc - 0x7b5c, staff + 8);
        c.put32(staff + 8, registry);
        for (Word n = 0; n < 6; n++) {
            auto at = candidates + n * width;
            c.put8(at + 0x43, n == 0 ? 0 : 0xff);
            c.put32(at, n == 1 ? ~0u : n);
            const Word competition = fixture + 0x4100 + n * 0x70;
            c.put32(registry + 4 * n, competition);
            c.put8(competition + 0x4a, n == 2 ? 0xff : n == 3 ? 3 : 0x82);
        }
        return s;
    }

    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        const auto list = c.sp() + 0x68;
        switch (target) {
        case 0x100e7040:
            require(c.r(3) == manager && c.r(4) == 3 && c.r(5) == 0xff && c.r(6) == 0x82, "Check directory");
            return Word(index);
        case 0x100e0250:
            require(c.r(3) == manager && c.r(4) == 3 && c.r(5) == 0x82 && !c.r(6), "Update before check");
            if (move) c.put32(book + 12, bookings + 0x100);
            return 0;
        case 0x107156b0:
            require(c.r(4) == Word(when) && c.r(5) == Word(season), "Fixture date");
            c.put16(c.r(3), c.r(4));
            c.put16(c.r(3) + 2, c.r(5));
            return c.r(3);
        case 0x10718130:
            require(c.r(3) == c.sp() + 0x50 && c.r(4) == c.u32(bans + 4) && c.r(5) == c.u32(bans + 8),
                    "Days from start");
            return Word(elapsed);
        case 0x10738c00:
            require(c.r(3) == list, "Temporary list address");
            c.put32(list + 4, 0);
            return list;
        case 0x1048b180:
            require(c.r(3) == staff + 4 && c.r(4) == std::uint16_t(day) && c.r(5) == Word(year) &&
                        c.r(6) == std::uint16_t(when) && c.r(7) == Word(season) && c.r(8) == (side == 2 ? 93u : 73u) &&
                        c.r(9) == list && c.r(10) == ~0u && c.u32(c.sp() + 0x38) == Word(-2) &&
                        c.u32(c.sp() + 0x3c) == (side == 2),
                    "Future fixture query");
            c.put32(list + 4, empty ? 0 : candidates);
            return 77;
        case 0x10738e00: {
            require(c.r(3) == list, "Advance fixture list");
            const auto item = c.u32(list + 12);
            require(!item || (item >= candidates && item <= candidates + 5 * width), "Invalid candidate");
            c.put32(list + 12, item == candidates + 5 * width ? 0 : item + width);
            return item;
        }
        case 0x10738c20:
            require(c.r(3) == list && c.r(4) == ~0u, "Temporary list cleanup");
            return 0xcafe;
        default:
            return alert(s, target, 0x330, 0x78, 0x60);
        }
    }

    void check(bool expected, bool interrupt = false) const {
        auto s = setup();
        auto out = exercise(*s, owner::suspended, *this, interrupt);
        require(guest::Cpu(*out).r(3) == expected, "Suspension result");
        if (!rows) require(!guest::Cpu(*out).u8(running), "Missing table stop flag");
        if (interrupt && rows && index != -1 && !move) {
            suite.compare(*s, owner::suspended,
                          {.reply = *this, .change = replace_at(book + 12, book + 12, bookings + 0x100)});
            guest::Cpu(*s).put32(book + 12, invalid);
            suite.compare(*s, owner::suspended, {.reply = *this, .fault = true});
        }
    }
};
} // namespace
void check_eligibility() {
    Query{.index = -1}.check(false, true);
    Query{.rows = 0}.check(false, true);
    Query{.id = -1}.check(false, true);
    Query{.move = true}.check(false, true);
    Query{.general = 0x80, .flags = 0x20}.check(false);
    Query{.general = 1, .flags = 0x40}.check(true, true);
    Query{.day = 95, .position = 2}.check(false);
    Query{.year = 2000, .days = 0}.check(true);
    Query{.year = 2002}.check(false);
    Query{.day = 97}.check(false);
    Query{.day = 97, .fixture_known = true, .when = 96}.check(false, true);
    Query{.day = 97, .fixture_known = true, .season = 2000}.check(false);
    Query{.day = 97, .fixture_known = true, .when = 97}.check(true, true);
    Query{.day = 97, .games = 1, .fixture_known = true, .side = 1}.check(false, true);
    Query{.day = 97, .games = 0, .fixture_known = true, .side = 2, .outside = true}.check(true, true);
    Query{.day = 97, .games = -1, .fixture_known = true, .season = 2002, .empty = true}.check(false, true);
    Query{.day = -1, .year = 2002, .fixture_known = true, .when = -1, .season = 2002}.check(true, true);
    for (int elapsed : {-1000, 4, 5, 6, 0x7fffffff}) {
        Query{.days = 5, .fixture_known = true, .elapsed = elapsed}.check(elapsed < 5, true);
    }
    for (int limit : {-128, -1, 0, 1, 4, 127})
        for (int served : {-128, -1, 0, 127})
            for (int position : {-32768, -1, 0, 1, 32767, 65537}) {
                Query{.games = limit, .served = served, .position = position}.check(limit >=
                                                                                    served + std::int16_t(position));
            }
}
} // namespace cm::checks::rulebooks

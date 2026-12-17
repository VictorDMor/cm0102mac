#include "fixture.hpp"
#include "compat/ruling_body/description.hpp"
namespace cm::checks::rulebooks {
namespace {
constexpr Word output = fixture + 0x3800;
struct Notice {
    Word phrase;
    Word capacity = 100;
    int row = 0, id = 0, cards = 1;
    bool warn = true, attached = true;
    int issuer = 0x82, body = 0x82;
    Word flags = 0;
    int year = 2001, day = 96, games = 2;
    bool future() const { return year > 2001 || (year == 2001 && day > 96); }
    Word operator()(State& s, Word entry, unsigned) const {
        guest::Cpu c(s);
        const Word name = c.sp() + 0x17c, reason = c.sp() + 0xa4, date = c.sp() + 0xe4, warning = c.sp() + 0x118;
        switch (entry) {
        case 0x100e7040:
            require(c.r(3) == manager && c.r(4) == 3 && c.r(5) == 0xff && c.r(6) == Word(body),
                    "Description directory");
            return Word(row);
        case 0x100e0250:
            require(!c.r(6) && c.r(5) == Word(body) && c.r(4) == 3, "Description service");
            c.put32(book + 12, invalid);
            return 0;
        case 0x10781320:
            require(c.r(3) == book, "Description virtual receiver");
            c.put32(c.sp() + 0x14, toc);
            c.set(2, 0x33994400);
            if (c.r(12) == 0x130001) {
                require(c.r(4) == bookings && c.r(7) == (attached ? directory : 0), "League of warned player");
                c.put8(c.r(5), Word(cards));
                c.put8(c.r(6), 0xfe);
                return warn ? 0x80 : 0x100;
            }
            require(c.r(12) == 0x130002 && c.r(4) == (id == -1 ? warning : name) && c.r(5) == 100 && c.r(6) == 4,
                    "Rulebook name");
            c.put32(c.r(4), 0x57575757);
            return 0;
        case 0x100e7780:
            require(c.r(3) == manager && c.r(4) == bans && c.r(5) == reason && c.r(6) == 30, "Reason field");
            c.put32(reason, 0x98989898);
            return 0;
        case 0x10715e00:
            require(future() && c.r(3) == bans + 4 && c.r(4) == date && c.r(5) == 50 && c.r(6) == 255,
                    "Start date phrase");
            c.put32(date, 0x37390000);
            return date;
        case 0x10717dd0:
            require(c.r(4) == today && c.r(5) == c.u32(bans + 4) && c.r(6) == c.u32(bans + 8), "Date interval");
            c.put16(c.r(3), 0xfffc);
            c.put16(c.r(3) + 2, 1);
            return 0;
        case 0x1030e880:
            require(c.r(3) == Word(11 - 361) && c.r(4) == c.sp() + (future() ? 0x84 : 0x64) && c.r(5) == 30 && !c.r(6),
                    "Day count phrase");
            c.put32(c.r(4), 0x34040000);
            return c.r(4);
        case 0x10727890:
            if (c.r(3) == name) {
                require(c.r(4) == pool + 0x23 && !body && flags == 0x40, "General name");
                c.put32(name, 0x55000000);
                return name;
            }
            require(phrase && c.r(3) == output && c.r(4) == pool + phrase && c.r(5) == 100 && c.r(6) == 100,
                    "Selected suspension phrase");
            if (id == -1) {
                if (cards == 1)
                    require(c.r(7) == warning, "One card");
                else
                    require(c.r(7) == 100 && c.r(8) == warning && c.r(9) == Word(cards < 0 ? -2 : cards), "Card count");
            } else if (future()) {
                if (games == 2)
                    require(c.r(8) == name && c.r(9) == date && c.r(10) == reason, "One future match");
                else
                    require(c.r(8) == (games > 0 ? Word(games - 1) : c.sp() + 0x84) && c.r(9) == name &&
                                c.r(10) == date && c.u32(c.sp() + 0x38) == reason,
                            "Future ban with stack argument");
            } else if (games == 2)
                require(c.r(7) == name && c.r(8) == reason, "One match");
            else if (games > 0)
                require(c.r(7) == Word(games - 1) && c.r(8) == name && c.r(9) == reason, "Several matches");
            else
                require(c.r(8) == c.sp() + 0x64 && c.r(9) == name && c.r(10) == reason, "Several days");
            c.put32(output, phrase);
            return output;
        default:
            return alert(s, entry, 0x3c7, 0xc4, 0x5c);
        }
    }
    void check() const {
        auto s = input(0x105bca10);
        guest::Cpu c(*s);
        c.set({{5, output}, {6, capacity}});
        c.put8(book + 5, Word(body));
        c.put32(person + 0x24, attached ? club : 0);
        c.put32(club + 0x30, directory);
        c.put32(table + 0x1c, 0x130001);
        c.put32(table + 0x18, 0x130002);
        c.put16(bookings + 6, Word(id));
        c.put32(bans + 12, ~0u);
        c.put8(bans + 14, Word(issuer));
        c.put8(bans + 0x14, flags);
        c.put16(bans + 4, Word(day));
        c.put16(bans + 6, Word(year));
        c.put8(bans, Word(games));
        c.put8(bans + 1, 1);
        c.put16(bans + 2, 11);
        auto result = exercise(*s, owner::describe_ban, *this);
        guest::Cpu out(*result);
        require(out.r(3) == bool(phrase) && out.r(2) == toc && out.u32(output) == phrase, "Description result");
        if (phrase && id == 0) {
            suite.compare(*s, owner::describe_ban,
                          {.reply = *this, .change = replace_at(bans + 12, bans + 12, 0x7fffffff)});
            c.put32(book + 12, invalid);
            suite.compare(*s, owner::describe_ban, {.reply = *this, .fault = true});
        }
    }
};
} // namespace
void check_description() {
    for (auto test :
         {Notice{0, 99}, Notice{.phrase = 0, .capacity = 0x80000001}, Notice{.phrase = 0, .row = -1},
          Notice{.phrase = 0, .id = -1, .warn = false}, Notice{.phrase = 0x2ec, .id = -1, .attached = false},
          Notice{.phrase = 0x331, .id = -1, .cards = 3}, Notice{.phrase = 0x331, .id = -1, .cards = 0},
          Notice{.phrase = 0x38b, .id = -1, .cards = -1}, Notice{.phrase = 0, .issuer = 2}, Notice{0x1c8},
          Notice{.phrase = 0x1c8, .issuer = -1, .flags = 0x40},
          Notice{.phrase = 0x21b, .issuer = 0, .body = 0, .flags = 0x40, .year = 2000, .games = 8},
          Notice{.phrase = 0x281, .day = -1, .games = -1}, Notice{.phrase = 0x2a, .year = 2002},
          Notice{.phrase = 0xa6, .day = 97, .games = 7}, Notice{.phrase = 0x135, .day = 32767, .games = 0}})
        test.check();
}
} // namespace cm::checks::rulebooks

#include "fixture.hpp"
#include "compat/ruling_body/review.hpp"
namespace cm::checks::rulebooks {
namespace {
struct Review {
    int year = 2001, day = 96;
    Word row = bookings;
    int ban = 0, matches = 2, held = 3;
    bool clear = false;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        switch (target) {
        case 0x10738e00:
            require(c.r(3) == reports, "Queue cursor");
            return c.u32(reports + 12);
        case 0x105bc2b0:
            require(c.r(3) == book && c.r(4) == 2 && !c.r(5), "Hearing player");
            return row;
        case 0x100e0250:
            require(c.r(3) == manager && c.r(4) == 2 && c.r(5) == 0x82 && !c.r(6), "Review existing ban");
            if (clear) c.put16(bookings + 6, 0xffff);
            return 0;
        case 0x100dfb30:
            require((ban == -1 || clear) && c.r(3) == manager && c.r(4) == 2 && c.r(5) == pending &&
                        c.u8(pending + 0x14) == 0x6f && c.u8(pending + 0x74) == 1,
                    "New suspension flags");
            return 0;
        case 0x100e0700:
            require(c.r(3) == manager && c.r(4) == people + 2 * 0x70 && c.r(5) == pending && c.r(6) == pending + 0x24,
                    "Suspension notice");
            return 0;
        case 0x10738e60:
            require(c.r(3) == reports && c.r(4) == pending, "Hearing removal");
            c.put32(reports + 4, pending + 0x80);
            return 0;
        default:
            throw std::runtime_error("Unknown hearing service");
        }
    }
    void check() const {
        auto s = input(0x105bbb10);
        guest::Cpu c(*s);
        c.set(4, today);
        c.put32(reports + 4, pending);
        c.put16(pending + 0x80 + 0x1a, 2002);
        c.put16(pending + 0x18, Word(day));
        c.put16(pending + 0x1a, Word(year));
        c.put8(pending + 0x1c, 0xaa);
        c.put32(pending + 0x20, 2);
        c.put8(pending, Word(matches));
        c.put16(pending + 2, 9);
        c.put8(pending + 0x14, 0xef);
        c.put16(bookings + 6, Word(ban));
        c.put8(bans, Word(held));
        c.put16(bans + 2, Word(held));
        c.put8(bans + 0x14, 0xc5);
        auto result = exercise(*s, owner::review_reports, *this);
        guest::Cpu out(*result);
        const bool due = year < 2001 || (year == 2001 && day <= 96);
        require(out.u32(reports + 4) == pending + (due ? 0x80 : 0), "First future hearing ends review");
        if (!due) return;
        require(out.u16(pending + 4) == std::uint16_t(day) && out.u16(pending + 6) == year &&
                    out.u8(pending + 8) == 0xaa,
                "Hearing date");
        if (row && ban != -1 && !clear) {
            auto previous = held == -1 ? 0 : held;
            require(out.u8(bans + 0x14) == 0xe5, "Ban extension flag");
            if (matches == -1)
                require(out.i16(bans + 2) == std::int16_t(previous + 9), "Extended days");
            else
                require(out.i8(bans) == std::int8_t(previous + matches), "Extended matches");
        }
        if (day == 96 && year == 2001) {
            suite.compare(*s, owner::review_reports,
                          {.reply = *this, .change = replace_at(today, pending + 0x18, 0x000107d3)});
            c.set(4, invalid);
            suite.compare(*s, owner::review_reports, {.reply = *this, .fault = true});
        }
    }
};
} // namespace
void check_review() {
    for (Review scenario : {Review{}, Review{2000, 32767}, Review{2001, 97}, Review{2001, -32768}, Review{2002, 0},
                            Review{2001, 96, 0}, Review{2001, 96, bookings, -1}, Review{2001, 96, bookings, 0, 3, 127},
                            Review{2001, 96, bookings, 0, 3, -1}, Review{2001, 96, bookings, 0, -1, 32767},
                            Review{2001, 96, bookings, 0, -1, -1}, Review{2001, 96, bookings, 0, 3, 1, true}})
        scenario.check();
    auto s = input(0x105bbb10);
    guest::Cpu c(*s);
    c.put32(book + 8, 0);
    exercise(*s, owner::review_reports, {});
    c.put32(book + 8, reports);
    c.put32(reports + 4, 0);
    exercise(*s, owner::review_reports, Review{});
}
} // namespace cm::checks::rulebooks

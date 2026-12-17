#include "fixture.hpp"
#include "compat/ruling_body/booking_changes.hpp"

namespace cm::checks::rulebooks {
namespace {
void reset_cards() {
    for (Word filter : {0u, club, club + 1}) {
        for (int count : {-1, 0, 1, 4}) {
            auto s = input(0x105bd480);
            guest::Cpu c(*s);
            c.set(4, filter);
            c.put32(book + 20, Word(count));
            for (unsigned n = 0; n < 4; ++n) {
                c.put32(bookings + n * 16, n == 1 ? ~0u : n);
                c.put8(bookings + n * 16 + 4, 5);
                c.put32(people + 0x70 * n + 0x24, club + n % 2);
            }
            if (!filter) c.put32(people_slot, invalid);
            auto result = exercise(*s, owner::clear_cards, {});
            for (int n = 0; n < 4; ++n) {
                const bool expected = n < count && n != 1 && (!filter || filter == club + n % 2);
                require(guest::Cpu(*result).u8(bookings + n * 16 + 4) == (expected ? 0 : 5),
                        "Club-specific card reset");
            }
            if (count == 4) {
                suite.compare(*s, owner::clear_cards, {.change = replace_at(bookings, book + 20, 1)});
                c.put32(book + 12, invalid);
                suite.compare(*s, owner::clear_cards, {.fault = true});
            }
        }
    }
}
void remove_reports() {
    const auto reply = [](State& s, Word entry, unsigned n) -> Word {
        guest::Cpu c(s);
        require(c.r(3) == reports || c.r(3) == reports + 0x20, "Pending report list");
        if (entry == 0x10738e60) {
            require(n == 2 || n == 5, "Removed the wrong report");
            return 0;
        }
        require(entry == 0x10738e00, "Pending report traversal");
        switch (n) {
        case 1:
            return pending;
        case 3:
            return pending + 0x80;
        case 4:
            return pending + 0x100;
        case 6:
            return 0;
        default:
            throw std::runtime_error("Unexpected report cursor");
        }
    };
    auto s = input(0x105bd4f0);
    guest::Cpu c(*s);
    c.put32(pending + 0x20, person);
    c.put32(pending + 0x80 + 0x20, person + 1);
    c.put32(pending + 0x100 + 0x20, person);
    c.put32(reports + 4, pending);
    exercise(*s, owner::remove_reports, reply);
    suite.compare(*s, owner::remove_reports,
                  {.reply = reply, .change = replace_at(pending + 0x20, book + 8, reports + 0x20)});
    c.put32(book + 8, 0);
    exercise(*s, owner::remove_reports, {});
    c.put32(book + 8, invalid);
    suite.compare(*s, owner::remove_reports, {.fault = true});
}
void clear_index() {
    for (Word row : {0u, bookings, invalid}) {
        auto s = input(0x105bc5c0);
        const auto reply = [=](State& st, Word target, unsigned) {
            guest::Cpu c(st);
            require(target == 0x105bc2b0 && c.r(3) == book && c.r(4) == person && !c.r(5), "Clear inserted a booking");
            return row;
        };
        if (row == invalid)
            suite.compare(*s, owner::clear_ban, {.reply = reply, .fault = true});
        else {
            auto out = exercise(*s, owner::clear_ban, reply);
            if (row) require(guest::Cpu(*out).i16(row + 6) == -1, "Cleared ban not vacant");
            suite.compare(*s, owner::clear_ban,
                          {.reply = reply, .change = replace_at(stack + 8, stack + 0x10, 0xabcdef)});
        }
    }
}
void carry_duration() {
    // Include a reference to the same record and an index with dirty upper bits.
    for (int held : {-2, -1, 0, 2})
        for (int days : {-1, 0, 2, 32767})
            for (int games : {-1, 0, 1, 127}) {
                auto s = input(0x105bc4f0);
                guest::Cpu c(*s);
                c.set(5, 0xabc00002);
                c.put16(bookings + 6, held);
                c.put16(bans + 48 + 2, 32766);
                c.put8(bans + 48, 250);
                const auto prior = bans + Word(held) * 24;
                c.put16(prior + 2, days);
                c.put8(prior, games);
                const auto reply = [=](State& state, Word target, unsigned n) -> Word {
                    guest::Cpu q(state);
                    if (n == 1) {
                        require(target == 0x105bc2b0 && q.r(3) == book && q.r(4) == person && q.r(5) == 1,
                                "Missing assignment booking");
                        return bookings;
                    }
                    require(n == 2 && target == 0x100e0090 && q.r(3) == manager && q.r(4) == person &&
                                q.r(5) == Word(q.i16(bookings + 6)),
                            "Retiring the previous ban");
                    q.put16(bookings + 6, 0xffff);
                    return 0;
                };
                auto out = exercise(*s, owner::assign_ban, reply, days == 2 && games == 1);
                require(guest::Cpu(*out).i16(bookings + 6) == 2, "Assigned ban");
                if (held == 0 && games == 1) {
                    suite.compare(*s, owner::assign_ban,
                                  {.reply = reply, .change = replace_at(prior + 2, bookings + 6, 0x12340000)});
                    c.put32(manager + 4, invalid);
                    suite.compare(*s, owner::assign_ban, {.reply = reply, .fault = true});
                }
            }
    auto s = input(0x105bc4f0);
    exercise(*s, owner::assign_ban, [](State&, Word, unsigned) { return 0u; });
}
} // namespace
void check_changes() {
    reset_cards();
    remove_reports();
    clear_index();
    carry_duration();
}
} // namespace cm::checks::rulebooks

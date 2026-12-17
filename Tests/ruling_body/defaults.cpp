#include "fixture.hpp"
#include "compat/ruling_body/defaults.hpp"

namespace cm::checks::rulebooks {
void check_defaults() {
    // These table defaults have no memory access, branch or child.
    // Vary the receiver, unused arguments and status bits anyway.
    struct Default {
        Word entry;
        Rewrite run;
        bool preserve;
        Word answer;
    };
    for (const Default method : {Default{0x105b3360, owner::default_slot_14, false, 0},
                                 {0x105b3370, owner::accept_extension, false, 1},
                                 {0x105b3380, owner::write_no_extension, true, 0},
                                 {0x105bc2a0, owner::ignore_cards, true, 0},
                                 {0x105bcee0, owner::no_warning, false, 0}}) {
        for (Word value : {0u, book, invalid, ~0u}) {
            auto s = input(method.entry);
            guest::Cpu c(*s);
            c.set({{3, value}, {4, ~value}, {5, invalid}});
            c.set_cr(0, value);
            auto out = exercise(*s, method.run, {});
            require(guest::Cpu(*out).r(3) == (method.preserve ? value : method.answer), "Rulebook default");
        }
    }
    {
        auto s = input(0x105bcf80);
        auto reply = [](State& state, Word target, unsigned) { return alert(state, target, 0x4a6); };
        auto out = exercise(*s, owner::missing_name, reply);
        require(!guest::Cpu(*out).u8(running), "Missing rulebook name did not signal an error");
        suite.compare(*s, owner::missing_name,
                      {.reply = reply, .change = replace_at(toc - 0x436c, toc - 0x7bac, running + 2)});
        guest::Cpu(*s).put32(toc - 0x7bac, invalid);
        suite.compare(*s, owner::missing_name, {.reply = reply, .fault = true});
    }
    for (Word result : {0u, 1u, 0x84130080u}) {
        auto s = input(0x105bcef0);
        guest::Cpu c(*s);
        c.set({{5, fixture + 0x345}, {6, fixture + 0x346}, {7, 0xff00abcd}});
        c.put32(table + 0x1c, 0x108bb7c0);
        c.put32(table + 0x100 + 0x1c, 0x108bb7c8);
        const auto reply = [=](State& state, Word entry, unsigned n) {
            guest::Cpu q(state);
            if (n == 1) {
                require(entry == 0x105bc2b0 && q.r(3) == book && q.r(4) == person && !q.r(5),
                        "Warning created a booking");
                return result ? bookings : 0u;
            }
            require(n == 2 && entry == 0x10781320 && q.r(3) == book && q.r(4) == bookings &&
                        q.r(5) == fixture + 0x345 && q.r(6) == fixture + 0x346 && q.r(7) == 0xff00abcd,
                    "Next-card method lost arguments");
            q.put32(q.sp() + 0x14, toc);
            q.set(2, 0x10203040);
            return result;
        };
        auto out = exercise(*s, owner::next_card, reply);
        require(guest::Cpu(*out).r(3) == result && guest::Cpu(*out).r(2) == toc, "Warning result or restored TOC");
        if (result) {
            suite.compare(*s, owner::next_card, {.reply = reply, .change = replace_at(book, book, table + 0x100)});
            c.put32(book, invalid);
            suite.compare(*s, owner::next_card, {.reply = reply, .fault = true});
        }
    }
}
} // namespace cm::checks::rulebooks

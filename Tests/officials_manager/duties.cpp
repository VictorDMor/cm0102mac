#include "fixture.hpp"
#include "support/required_file.hpp"
#include "compat/officials_manager/duties.hpp"
#include "compat/officials_manager/lifetime.hpp"

namespace cm::checks::officials_manager {
void check_duties() {
    for (Word n : {0u, 4u, ~0u}) {
        auto s = input(0x102d15d0);
        guest::Cpu(*s).put32(object + 4, n);
        check_variants(*s, owner::clear_duties);
    }
    auto day = input(0x102d15d0);
    suite.compare(*day, owner::clear_duties, {.on_write = replace(duties, object + 8, duties + 10)});
    suite.compare(*day, owner::clear_duties, {.on_write = replace(duties, object + 4, 1)});
    guest::Cpu(*day).put32(object + 8, invalid);
    suite.compare(*day, owner::clear_duties, {.fault = true});

    auto row = input(0x102d36b0);
    check_variants(*row, owner::duty);
    suite.compare(*row, owner::duty, {.change = replace(object + 8, official, 3)});
    guest::Cpu(*row).put32(object + 8, invalid);
    suite.compare(*row, owner::duty, {.fault = true});

    for (int birth : {-1, 112, 113, 114, 32767}) {
        auto s = input(0x102d5a50, official);
        guest::Cpu c(*s);
        c.put16(official + 28, birth);
        c.put16(official + 30, 1970);
        c.put32(today, 113 << 16 | 2001);
        check_variants(*s, owner::age);
    }
    auto missing = input(0x102d5a50, 0);
    const Alert alert{2657, 0x40, 0x38};
    check_variants(*missing, owner::age, alert);
    suite.compare(*missing, owner::age, {.reply = alert, .change = replace(toc - 0x50cc, toc - 0x7bac, running + 1)});
    suite.compare(*input(0x102d5a50, invalid), owner::age, {.fault = true});
}

void check_lifetime() {
    const Reply reply = [](State& s, Word target, unsigned) {
        guest::Cpu c(s);
        require(target == dispose || (target == release && c.r(3) == object), "Release target");
        c.put8(c.r(3), 0xde);
        return 0x73;
    };
    check_variants(*input(0x102d0dc0, 0), owner::destroy);
    for (unsigned mask = 0; mask < 8; ++mask) {
        auto s = input(0x102d0dc0, object, mask ? 0xff000001u : 0x8000u);
        guest::Cpu c(*s);
        if (!(mask & 1)) c.put32(object + 8, 0);
        if (!(mask & 2)) c.put32(object + 12, 0);
        if (!(mask & 4)) c.put32(object, 0);
        check_variants(*s, owner::destroy, reply);
    }
    auto s = input(0x102d0dc0, object, 0);
    suite.compare(*s, owner::destroy, {.reply = reply, .on_write = replace(duties, object + 12, 0)});
    suite.compare(*s, owner::destroy, {.reply = reply, .on_write = mark_empty});
    const auto shifted = check_variants(*input(0x102d0dc0, object, 1), owner::destroy,
        [](State& state, Word target, unsigned) {
            guest::Cpu c(state);
            if (target == dispose) {
                require(c.r(3) == duties, "Skipped live disposal");
                c.set(30, output);
                c.put32(output + 8, duties);
            } else {
                require(target == release && c.r(3) == output, "Released stale manager");
                c.set(30, other);
            }
            return 0u;
        });
    guest::Cpu result(*shifted);
    require(result.r(3) == other && result.u32(object + 8) == duties && !result.u32(output + 8),
            "Wrong owner after disposal");
    suite.compare(*input(0x102d0dc0, invalid), owner::destroy, {.fault = true});
}
} // namespace cm::checks::officials_manager

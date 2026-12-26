#include "fixture.hpp"
#include "compat/officials_manager/groups.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word active = 0x104646d0;
Word replies(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    if (target == active) {
        require(c.r(3) == 3 && c.r(4) == league, "Competition lookup");
        return 0x101;
    }
    if (target == random_word) return 0x82340000;
    require(target == 0x102d23b0 && (c.r(3) == 10 || c.r(3) == Word(-10)), "Correction limit");
    return 1;
}

void cases(Word entry, Rewrite run, bool copy) {
    auto s = input(entry, object, competition);
    guest::Cpu c(*s);
    c.set(5, output);
    c.set(4, 0);
    check_variants(*s, run);
    c.set(4, competition);
    c.put32(table + 12, 0);
    check_variants(*s, run);
    c.put32(table + 12, league);
    for (int kind : {2, 4}) {
        c.put8(league + 66, kind);
        check_variants(*s, run);
    }
    c.put8(league + 66, -1);
    check_variants(*s, run, [](State&, Word, unsigned) { return 0x100; });

    for (Word i = 0; i < 103; ++i) {
        const auto at = records + 20 * i;
        c.put32(at, i + 1);
        c.put32(at + 4, i ? 0x40123456 : 0x7fc0a5a5);
        c.put32(at + 8, 0x80000000 + i);
        c.put32(at + 12, 0xff0187ab);
        c.put32(at + 16, 0xf0112233);
        c.put32(output + 20 * i + 16, 0x12aabbcc);
    }
    c.put32(groups + 8, 1);
    for (Word size : {0u, 1u, 2u, 3u, 4u, 5u, 100u, 101u, ~0u, 0x8000ffffu}) {
        c.put32(groups + 4, size);
        const auto result = check_variants(*s, run, replies);
        guest::Cpu after(*result);
        if (size == 101) {
            require(after.r(3) == (copy ? 101 : 100), "Count cap applied to wrong operation");
            if (copy) require(after.u32(output + 2016) == 0xf0aabbcc, "Overwrote grade padding");
        }
    }

    c.put16(groups + 16, 4);
    c.put32(groups + 32, 1);
    c.put32(groups + 48, 3);
    c.put32(groups + 36, 0);
    c.put32(groups + 40, 3);
    c.put32(groups + 64, 3);
    c.put32(groups + 56, 5);
    check_variants(*s, run, replies);
    suite.compare(*s, run, {.reply = replies, .change = replace(groups + 48, object + 12, groups + 260)});
    suite.compare(*s, run, {.reply = replies, .change = replace(groups + 32, competition, 4)});
    if (copy) {
        suite.compare(*s, run, {.reply = replies, .on_write = replace(output, object, records + 20)});
        c.set(5, records + 4);
        check_variants(*s, run, replies);
        c.set(5, records + 20);
        check_variants(*s, run, replies);
        c.set(5, invalid);
        suite.compare(*s, run, {.reply = replies, .fault = true});
        c.set(5, output);
    }

    c.put32(competition + 8, 0);
    for (int n : {0, 3, -3, 65536, -65536}) {
        c.put32(nations, n);
        // A zero sample with negative wide bound is capped at bound-1.
        c.put32(object + 12, n == -65536 ? groups + 65537 * 260 : groups);
        for (bool rollover : {false, true}) {
            seed(c, 0, 0, rollover ? 0 : 128);
            c.put32(draw_table, 0);
            check_variants(*s, run, replies);
        }
    }
    c.put32(competition + 8, invalid);
    suite.compare(*s, run, {.reply = replies, .fault = true});
}
} // namespace
void check_groups() {
    cases(0x102d5220, owner::copy_grades, true);
    cases(0x102d55f0, owner::grade_count, false);
}
} // namespace cm::checks::officials_manager

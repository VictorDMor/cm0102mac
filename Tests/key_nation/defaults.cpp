#include "fixture.hpp"
#include "compat/key_nation/defaults.hpp"
namespace cm::checks::nations {
namespace {
void preference(Word entry, Rewrite fn, bool region) {
    constexpr Word another = nation + 0x180;
    auto s = input(entry);
    guest::Cpu c(*s);
    c.put32(toc - 0x64c4, cells);
    auto expect = [&](Word value) {
        auto out = suite.compare(*s, fn, {.mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == value, "Configured country and fallback priority");
    };
    expect(0);
    c.put32(row(32), nation);
    c.put32(row(33), nation);
    expect(0);
    c.put8(nation + 0x120, 2);
    const auto result = region ? continent : nation;
    expect(result);
    c.put32(row(32), 0);
    expect(result);
    c.put32(cells, another);
    expect(region ? continent : another);
    c.put32(another + 0x74, continent + 4);
    expect(region ? continent + 4 : another);
    c.put32(cells, 0);
    auto out = suite.compare(*s, fn, {.change = replace_at(row(1), row(33), 0)});
    require(!out->r<4>(12), "Stale preferred nation");
    c.put32(toc - 0x7b44, invalid);
    suite.compare(*s, fn, {.fault = true});
}
void serials() {
    auto s = input(0x10191c40);
    guest::Cpu c(*s);
    c.put32(toc - 0x73f0, cells);
    constexpr Word another = nation + 0x180;
    for (Word i = 0; i < 34; ++i) {
        c.put32(row(i), i % 3 == 0 ? 0 : i % 3 == 1 ? another : nation);
        c.put8(row(i) + 0x14, 0x7d);
    }
    c.put8(nation + 0x120, 0x80);
    auto out = suite.compare(*s, owner::number_calendars, {.mutation = true, .repeat_unobserved = true});
    guest::Cpu final(*out);
    Word n = 0;
    for (Word i = 0; i < 34; ++i)
        require(final.u8(row(i) + 0x14) == (i % 3 == 1 ? 0x7d : n++), "Regional and active rows");
    require(n == final.u8(cells), "Calendar count");
    suite.compare(*s, owner::number_calendars, {.change = replace_at(row(3), row(4), 0)});
    c.put32(row(1), invalid);
    suite.compare(*s, owner::number_calendars, {.fault = true});
}
} // namespace
void check_defaults() {
    preference(0x10192250, owner::default_region, true);
    preference(0x101922e0, owner::default_nation, false);
    serials();
}
} // namespace cm::checks::nations

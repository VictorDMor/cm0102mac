#include "fixture.hpp"
#include "compat/key_nation/lifetime.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word make = 0x10191cd0, release = 0x10191e20, save = 0x10191ee0, ctor = 0x101935f0, descriptor = 0x10781320,
               build_date = 0x107156f0, empty_date = 0x10715880, free_array = 0x10775170;

void construct() {
    auto s = input(ctor);
    guest::Cpu c(*s);
    for (Word dest : {row(0), row(33), row(1) + 1, stack - 0x80}) {
        c.set(3, dest);
        const auto initialize = [=](State& s, Word t, unsigned n) {
            guest::Cpu c(s);
            require(t == empty_date && c.r(3) == dest + (n == 1 ? 0x2c : 0x3c), "Embedded dates");
            c.put32(c.r(3), 0x002807b4);
            c.put8(c.r(3) + 4, n);
            return 0xff654321u;
        };
        auto value =
            suite.compare(*s, owner::construct_row, {.reply = initialize, .mutation = true, .repeat_unobserved = true});
        require(value->r<4>(12) == dest && value->memory.read<1>(dest + 0x40) == 2, "Calendar constructor result");
        for (unsigned n : {1u, 2u}) suite.compare(*s, owner::construct_row, {.reply = initialize, .stop_at = n});
        suite.compare(*s, owner::construct_row,
                      {.reply = initialize, .on_write = replace_at(stack + 8, stack - 4, 0xbeeffeed)});
    }
    c.set(1, invalid);
    suite.compare(*s, owner::construct_row, {.fault = true});
}

void toc_return(guest::Cpu& c) {
    c.put32(c.sp() + 0x14, toc);
    c.set(2, invalid);
}

void constructors() {
    auto s = input(make);
    guest::Cpu c(*s);
    constexpr Word handler = 0x240132, disabled = fixture + 0x2340;
    for (unsigned i : {0u, 1u, 32u, 33u}) {
        c.put32(row(i) + 8, handler + i);
    }
    c.put32(row(1), disabled);
    c.put32(row(6), nation);
    c.put32(row(33), nation);
    c.put8(nation + 0x120, 0x80);
    const auto answer = [](State& s, Word t, unsigned n) {
        guest::Cpu c(s);
        if (t == descriptor) {
            const Word ordinal = (n - 1) / 3;
            const auto i = ordinal == 0 ? 0 : ordinal == 1 ? 32 : 33;
            require(c.r(3) == row(i) && c.r(12) == handler + i, "Competition callback");
            for (Word at : {c.r(3) + 0x34, c.r(3) + 0x44}) {
                c.put16(at, -7);
                c.put8(at + 2, 0xe3);
                c.put16(at + 4, 0xea23);
                c.put16(at + 6, -20);
            }
            toc_return(c);
            return 0x101u;
        }
        require(t == build_date && c.r(3) == c.sp() + (n % 3 ? 0x40 : 0x38) && c.r(4) == Word(-7) && c.r(5) == 0xe3 &&
                    (c.r(6) == 0xea23 || c.r(6) == 0xea24) && c.r(7) == Word(-20),
                "Calendar date specification");
        c.put16(c.r(3), -int(n));
        c.put16(c.r(3) + 2, c.r(6));
        c.put8(c.r(3) + 4, n);
        return 0xfadeu;
    };
    auto result =
        suite.compare(*s, owner::create_competitions, {.reply = answer, .mutation = true, .repeat_unobserved = true});
    require(result->r<4>(12) == 1 && result->memory.read<1>(row(33) + 0x40) == 9, "Last date flags");
    for (unsigned stop = 1; stop <= 9; ++stop)
        suite.compare(*s, owner::create_competitions, {.reply = answer, .stop_at = stop});
    for (unsigned stop = 0; stop <= 5; ++stop) {
        auto failure = suite.compare(*s, owner::create_competitions,
                                     {.reply =
                                          [](State& s, Word t, unsigned n) {
                                              if (n != 1) return alert(s, t, 0x1d1, 0x50, 0x48);
                                              guest::Cpu c(s);
                                              toc_return(c);
                                              return 0x100u;
                                          },
                                      .stop_at = stop});
        if (!stop) require(!failure->r<4>(12) && !failure->memory.read<1>(running), "Construction failure");
    }
    auto shifted = suite.compare(*s, owner::create_competitions,
                                 {.reply = answer, .change = replace_at(row(33) + 0x34, row(33) + 0x48, 0xea24ffec)});
    require(shifted->memory.read<2>(row(33) + 0x3e) == 0xea24, "Changed end year");
    // The restored TOC and both date reads use the stack left by
    // the callee. A fault must retain all earlier stores.
    for (unsigned at : {1u, 2u, 3u}) {
        suite.compare(*s, owner::create_competitions,
                      {.reply =
                           [=](State& s, Word t, unsigned n) {
                               const auto result = answer(s, t, n);
                               if (n == at) guest::Cpu(s).set(1, invalid);
                               return result;
                           },
                       .fault = true});
    }
    c.put32(row(33), invalid);
    suite.compare(*s, owner::create_competitions, {.reply = answer, .fault = true});
}

void visit(bool teardown) {
    auto s = input(teardown ? release : save);
    guest::Cpu c(*s);
    constexpr Word vtable = fixture + 0x2100, second = competition + 0x30, other = cells + 0x40;
    auto fn = teardown ? owner::release_competitions : owner::save_competitions;
    c.put32(row(3) + 0xc, 3);
    c.put32(row(3) + 0x10, cells);
    c.put32(row(33) + 0xc, -1);
    c.put32(row(33) + 0x10, other);
    c.put32(cells, competition);
    c.put32(cells + 8, second);
    c.put32(competition, vtable);
    c.put32(second, vtable + 0x50);
    for (auto at : {vtable, vtable + 0x50}) {
        c.put32(at + 8, at + 1);
        c.put32(at + 0x24, at + 2);
    }
    const auto answer = [=](State& s, Word t, unsigned n) {
        guest::Cpu c(s);
        if (t == free_array) {
            require(teardown && (c.r(3) == cells || c.r(3) == other), "Freed list");
            return 0x5a5au;
        }
        const Word offset = n == 1 ? 0 : 0x50;
        require(t == descriptor && c.r(12) == vtable + offset + (teardown ? 1 : 2) && c.r(4) == 1 &&
                    c.r(3) == (n == 1 ? competition : second),
                "Competition method");
        toc_return(c);
        c.put8(c.r(3) + 8, n);
        return 0u;
    };
    auto result = suite.compare(*s, fn, {.reply = answer, .mutation = true, .repeat_unobserved = true});
    require(result->memory.read<1>(second + 8) == 2 &&
                result->memory.read<4>(row(3) + 0x10) == (teardown ? 0 : cells) &&
                result->memory.read<4>(cells + 8) == (teardown ? 0 : second),
            "List lifetime");
    for (unsigned stop = 1; stop <= (teardown ? 4u : 2u); ++stop)
        suite.compare(*s, fn, {.reply = answer, .stop_at = stop});
    c.put32(other, second);
    auto changed = suite.compare(*s, fn,
                                 {.reply =
                                      [=](State& s, Word t, unsigned n) {
                                          auto result = answer(s, t, n);
                                          if (t == descriptor) {
                                              guest::Cpu c(s);
                                              c.put32(row(3) + 0xc, 1);
                                              c.put32(row(3) + 0x10, other);
                                          }
                                          return result;
                                      },
                                  .mutation = true});
    require(changed->memory.read<4>(cells) == competition &&
                changed->memory.read<4>(other) == (teardown ? 0 : second) && !changed->memory.read<1>(second + 8),
            "Replaced list");
    suite.compare(*s, fn, {.reply = answer, .change = replace_at(cells, row(3) + 0xc, 1)});
    for (Word replacement : {0u, invalid}) {
        auto failed = suite.compare(*s, fn,
                                    {.reply =
                                         [=](State& s, Word t, unsigned n) {
                                             auto result = answer(s, t, n);
                                             guest::Cpu(s).put32(row(3) + 0x10, replacement);
                                             return result;
                                         },
                                     .fault = true});
        require(failed->memory.read<4>(cells) == competition && failed->memory.read<1>(competition + 8) == 1,
                "Did not reread replaced list after callback");
    }
    c.put32(second, invalid);
    suite.compare(*s, fn, {.reply = answer, .fault = true});
    c.put32(row(3) + 0xc, 0);
    suite.compare(*s, fn, {.reply = answer, .mutation = true});
    c.put32(row(3) + 0x10, 0);
    c.put32(row(33) + 0x10, 0);
    suite.compare(*s, fn, {.mutation = true});
}
} // namespace
void check_lifetime() {
    construct();
    constructors();
    visit(false);
    visit(true);
}
} // namespace cm::checks::nations

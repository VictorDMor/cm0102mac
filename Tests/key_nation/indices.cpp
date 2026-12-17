#include "fixture.hpp"
#include "compat/key_nation/index.hpp"
#include "compat/key_nation/groups.hpp"

namespace cm::checks::nations {
namespace {
constexpr Word club_calendar = 0x10191fd0, competition_calendar = 0x10192130, range_gate = 0x100c7d00,
               first = 0x10192740, second = 0x10192860;
void clubs() {
    auto s = input(club_calendar);
    scan_limits(*s, owner::club_index, [](State&, Word, unsigned) { return 0u; }, 0x1019202c, 29, 3);
    guest::Cpu c(*s);
    auto run = [&](Word initial, Word repeat, unsigned expected, bool moved = false) {
        const auto reply = [=](State& s, Word t, unsigned n) {
            if (t != range_gate) return alert(s, t, 0x262);
            require(guest::Cpu(s).r(3) == club && n <= 2, "Range check input");
            if (n == 2 && moved) guest::Cpu(s).put32(club + 0x2c, nation);
            return n == 1 ? initial : repeat;
        };
        auto out = suite.compare(*s, owner::club_index, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == expected, "Club calendar result");
        return out;
    };
    auto error = run(0, 0, 0);
    require(!error->memory.read<1>(running), "Missing active nation");
    for (unsigned i = 1; i <= 5; ++i)
        suite.compare(*s, owner::club_index,
                      {.reply = [](State& s, Word t, unsigned) { return t == range_gate ? 0 : alert(s, t, 0x262); },
                       .stop_at = i});
    c.put32(row(33), nation);
    run(0, 0, 33);
    run(0x100, 0, 33);
    suite.compare(*s, owner::club_index,
                  {.reply = [](State&, Word, unsigned) { return 0u; }, .change = replace_at(row(2), row(3), nation)});
    c.put8(nation + 0x120, 0);
    run(0, 0, 3);
    run(0, 1, 1);
    c.put32(row(17) + 4, continent);
    run(0, 0, 17);
    c.put32(club + 0x2c, 0);
    run(0, 0, 3);
    run(1, 0, 17, true);
    run(1, 1, 1);
    suite.compare(*s, owner::club_index, {.reply = [](State&, Word, unsigned) { return 1u; }, .stop_at = 2});
    c.put32(club + 0x2c, invalid);
    suite.compare(*s, owner::club_index, {.reply = [](State&, Word, unsigned) { return 0u; }, .fault = true});
}
void competitions() {
    auto s = input(competition_calendar);
    guest::Cpu c(*s);
    c.set(3, competition);
    c.put32(competition, 0x813);
    c.put32(competition + 8, nation);
    scan_limits(*s, owner::competition_index, {}, 0x10192160, 31, 3);
    auto run = [&](Word a, Word b, Word expected) {
        const auto reply = [=](State& s, Word t, unsigned n) {
            require((n == 1 ? t == first : t == second) && guest::Cpu(s).r(3) == competition,
                    "Competition group input");
            return n == 1 ? a : b;
        };
        auto out =
            suite.compare(*s, owner::competition_index, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == expected, "Competition index");
    };
    run(0, 0, 4);
    c.put32(row(5), nation);
    run(1, 1, 5);
    suite.compare(*s, owner::competition_index, {.change = replace_at(row(2), row(4), nation)});
    c.put32(competition + 8, 0);
    run(0xff, 1, 0);
    run(0x100, 0x101, 1);
    c.put32(toc - 0x68bc, cells);
    c.put32(toc - 0x6960, cells + 4);
    c.put32(cells, 0x813);
    run(0, 0, 2);
    c.put32(cells, 0x812);
    c.put32(cells + 4, 0x813);
    run(0, 0, 2);
    c.put32(cells + 4, 0x814);
    run(0, 0, 3);
    c.put32(competition + 4, continent);
    run(0, 0, 3);
    c.put32(row(5) + 4, continent);
    run(0, 0, 3);
    c.put32(row(33) + 4, continent);
    run(0, 0, 33);
    for (unsigned n : {1u, 2u})
        suite.compare(*s, owner::competition_index, {.reply = [](State&, Word, unsigned) { return 0u; }, .stop_at = n});
    c.put32(toc - 0x6960, invalid);
    suite.compare(*s, owner::competition_index, {.reply = [](State&, Word, unsigned) { return 0u; }, .fault = true});
}
void membership(Word entry, Rewrite fn, std::initializer_list<unsigned> slots, Word line) {
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set(3, competition);
    Word n = 0;
    for (auto slot : slots) {
        c.put32(toc - slot, cells + 4 * n);
        c.put32(cells + 4 * n, 0x80110000 + n);
        ++n;
    }
    for (Word i = 0; i <= n; ++i) {
        c.put32(competition, 0x80110000 + i);
        auto out = suite.compare(*s, fn, {.mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == (i < n), "Membership result");
    }
    auto out = suite.compare(*s, fn, {.change = replace_at(cells, cells + 4, 0x80110000 + n)});
    require(out->r<4>(12) == 1, "Changed live competition ID");
    c.set(3, invalid);
    suite.compare(*s, fn, {.fault = true});
    c.set(3, 0);
    for (unsigned stop = 0; stop <= 4; ++stop)
        suite.compare(*s, fn,
                      {.reply = [=](State& s, Word t, unsigned) { return alert(s, t, line); }, .stop_at = stop});
}
} // namespace
void check_indices() {
    clubs();
    competitions();
    membership(first, owner::first_group, {0x7bc0, 0x7ae8, 0x7ae0, 0x7adc, 0x7aec, 0x7ad8, 0x7ae4}, 0x3cc);
    membership(second, owner::second_group,
               {0x7a40, 0x6948, 0x7af0, 0x6950, 0x694c, 0x6940, 0x6944, 0x6a3c, 0x6b00, 0x693c}, 0x3e4);
}
} // namespace cm::checks::nations

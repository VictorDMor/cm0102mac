#include "fixture.hpp"
namespace cm::checks::virtuals {
namespace {
void seed(guest::Cpu c, int slot, unsigned n, Word value) {
    const auto cell = cells + 4 * n;
    c.put32(toc + slot, cell);
    c.put32(cell, value);
}
void club_cases() {
    constexpr Word entry = 0x10432450;
    auto state = input(entry);
    guest::Cpu c(*state);
    c.set(4, club);
    seed(c, -0x7208, 0, 0xffffffff);
    seed(c, -0x7204, 1, 0);
    for (Word has_nation : {0u, nation})
        for (Word id : {0xffffffffu, 0u, 0x80000000u, 1u}) {
            c.put32(club + 0x2c, has_nation);
            c.put32(club, id);
            auto result =
                suite.compare(*state, owner::eligible_club, {.mutation = id == 0x80000000u, .repeat_unobserved = true});
            require(guest::Cpu(*result).r(3) == (has_nation && id != 0xffffffffu && id != 0), "Club selection");
        }
    suite.compare(*state, owner::eligible_club, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (at == club && !e.mutated) {
            e.mutated = true;
            guest::Cpu(s).put32(cells, 1);
        }
    }});
    for (int slot : {-0x7208, -0x7204}) {
        auto t = clone(*state);
        guest::Cpu(*t).put32(toc + slot, invalid);
        suite.compare(*t, owner::eligible_club, {.fault = true, .repeat_unobserved = true});
    }
    c.set(4, invalid);
    suite.compare(*state, owner::eligible_club, {.fault = true});
    suite.report(entry, 18, {});
}
void league_cases() {
    constexpr Word entry = 0x104324a0;
    constexpr int slots[] = {-0x6854, -0x6850, -0x684c, -0x6930, -0x683c};
    auto state = input(entry);
    guest::Cpu c(*state);
    c.set(3, club);
    seed(c, -0x7a24, 7, 0x80000000);
    for (unsigned i = 0; i < 5; ++i) seed(c, slots[i], i, 10 + i);
    for (Word home : {0u, nation})
        for (Word key : {0u, 0x80000000u})
            for (Word division : {0u, league})
                for (Word id = 9; id < 16; ++id) {
                    c.put32(club + 0x2c, home);
                    c.put32(club + 0x30, division);
                    c.put32(nation + 0x68, key);
                    c.put32(league, id);
                    auto r = suite.compare(*state, owner::additional_league,
                                           {.mutation = id == 15, .repeat_unobserved = true});
                    const bool yes = home && key && division && (id < 10 || id == 15);
                    require(guest::Cpu(*r).r(3) == yes, "League selection");
                }
    suite.compare(*state, owner::additional_league, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (at == cells && !e.mutated) {
            e.mutated = true;
            guest::Cpu(s).put32(cells + 16, 15);
        }
    }});
    for (Word where : {club + 0x2c, club + 0x30, toc - 0x7a24, toc - 0x6854, toc - 0x6850, toc - 0x684c, toc - 0x6930,
                       toc - 0x683c}) {
        auto t = clone(*state);
        guest::Cpu(*t).put32(where, invalid);
        suite.compare(*t, owner::additional_league, {.fault = true, .repeat_unobserved = true});
    }
    c.set(3, invalid);
    suite.compare(*state, owner::additional_league, {.fault = true});
    suite.report(entry, 38, {});
}
} // namespace
void check_selection() {
    club_cases();
    league_cases();
}
} // namespace cm::checks::virtuals

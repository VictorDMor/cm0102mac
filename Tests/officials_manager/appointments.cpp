#include "fixture.hpp"
#include "compat/officials_manager/appointments.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word match_row = fixture + 0x9000, home = match_row + 128, away = home + 128,
               country = away + 128, continent = country + 1600, other_continent = continent + 48,
               continent_count = continent + 96, friendlies = continent_count + 8, answer = friendlies + 8,
               visits = answer + 4, draws = visits + 32;

struct Match {
    bool exhibition = false;
    int busy = 0;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        if (target == friendly) {
            require(c.r(3) == friendlies && c.r(4) == competition, "Friendly query");
            return exhibition ? 0x180 : 0x100;
        }
        if (target == random_word) return 0x87650000;
        if (target == 0x102d23b0) {
            c.put32(draws, c.u32(draws) + 1);
            return 0;
        }
        require(target == occupied && c.r(3) == object, "Duty query");
        const Word i = c.u32(visits);
        require(i < 6, "Failed to stop after wrapping");
        c.put32(visits, i + 1);
        c.put32(visits + 4 * (i + 1), c.r(4));
        return int(i) < busy ? 0x1ff : 0x100;
    }
};

auto fixture_input(int kind = 0) {
    auto s = input(0x102d2930, object, match_row);
    guest::Cpu c(*s);
    c.set(5, answer);
    c.put32(match_row + 20, competition);
    c.put32(match_row + 28, home);
    c.put32(match_row + 32, away);
    c.put8(league + 66, kind);
    c.put32(toc - 0x7b54, friendlies - 4);
    c.put32(friendlies - 4, friendlies);
    c.put32(toc - 0x7524, continent_count);
    c.put32(continent_count, 2);
    c.put32(nations + 4, country);
    c.put32(competition + 4, continent);
    c.put32(competition + 8, country);
    c.put32(home + 44, country);
    c.put32(away + 44, country + 296);
    c.put32(continent + 8, 0);
    c.put32(other_continent + 8, 9);
    c.put16(answer, 0xbabe);
    for (Word i = 0; i < 4; ++i) {
        c.put32(country + 296 * i + 104, i);
        c.put32(country + 296 * i + 116, continent);
        c.put32(groups + 260 * i + 4, 4);
        c.put32(groups + 260 * i + 8, 4 * i);
    }
    for (Word i = 0; i <= 32; ++i) c.put16(draw_table + 2 * i, 0);
    return s;
}

auto exercise(State& s, Match plan = {}) {
    return check_variants(s, owner::appoint, plan);
}

// With two names the original draws modulo one. The second official is
// reachable only through the availability walk, even with an odd sample.
void two_officials() {
    auto s = fixture_input();
    guest::Cpu c(*s);
    c.put32(groups + 4, 2);
    for (Word sample : {0u, 1u, 65535u}) {
        c.put16(draw_table + 2, sample);
        for (int busy : {0, 1, 2}) {
            auto result = exercise(*s, {.busy = busy});
            guest::Cpu out(*result);
            require(out.u32(visits + 4) == official && out.u16(answer) == (busy == 1 ? 1 : 0),
                    "Two-official choice or wraparound changed");
            require(out.u32(visits) == (busy ? 2u : 1u) && out.u32(cursor) == draw_table + 2,
                    "Duty walk consumed an extra visit or draw");
        }
    }
}

void walk() {
    auto s = fixture_input();
    guest::Cpu c(*s);
    c.put32(match_row, -2);
    const auto skipped = exercise(*s);
    require(guest::Cpu(*skipped).u16(answer) == 0xbabe, "Skipped match chose an official");
    c.put32(match_row, 0);
    c.put16(draw_table + 2, 2);
    const auto result = exercise(*s, {.busy = 4});
    guest::Cpu out(*result);
    require(out.u16(answer) == 2 && out.u32(visits) == 4, "Busy fallback");
    for (Word i = 0; i < 4; ++i)
        require(out.u32(visits + 4 + 4 * i) == official + 44 * ((i + 2) % 4), "Duty order");
    const auto last = exercise(*s, {.busy = 1});
    require(guest::Cpu(*last).u16(answer) == 3, "Last official not tried");
    exercise(*s, {.exhibition = true});
    for (int kind : {-1, 0, 1, 2, 3, 4, 5}) {
        c.put8(league + 66, kind);
        exercise(*s);
    }

    c.put16(groups + 16, 3);
    c.put32(groups + 32, 3);
    c.put32(groups + 20, 5);
    c.put32(groups + 24, 1);
    c.put32(groups + 48, 2);
    c.put32(groups + 64, 3);
    c.put32(groups + 52, 7);
    c.put32(groups + 56, 1);
    require(guest::Cpu(*exercise(*s)).u16(answer) == 7, "Assignment did not keep last matching row");
    c.put32(competition + 8, 0);
    exercise(*s);
    c.put32(home + 44, 0);
    exercise(*s);
    c.put32(table + 12, 0);
    c.put32(home + 44, country);
    exercise(*s);
    c.put32(match_row + 20, 0);
    exercise(*s);
}

void international() {
    auto s = fixture_input(4);
    guest::Cpu c(*s);
    const auto choice = exercise(*s);
    require(guest::Cpu(*choice).u16(answer) == 11, "Third nation, last quarter");
    c.put32(competition + 4, 0);
    exercise(*s);
    c.put32(country + 116, 0);
    exercise(*s);
    c.put32(country + 296 + 116, 0);
    exercise(*s);
    c.put32(country + 296 * 2 + 116, other_continent);
    c.put32(country + 296 * 3 + 116, 0);
    const auto fallback = exercise(*s);
    require(guest::Cpu(*fallback).u16(answer) == 3, "No neutral nation fallback");
    c.put32(home + 44, 0);
    exercise(*s);
    c.put32(away + 44, 0);
    exercise(*s);
    c.put32(country + 116, continent);
    c.put16(draw_table + 4, 3);
    exercise(*s);
    c.put32(groups + 4, 11);
    exercise(*s);
}

// A pool reduced to zero still consumes a draw and checks the first
// duty. This applies to the small international quarter as well.
void empty_pools() {
    for (Word size : {0u, 1u, 2u, 3u}) {
        const bool international = size != 0;
        auto s = fixture_input(international ? 4 : 3);
        guest::Cpu c(*s);
        c.put32(groups + (international ? 2 * 260 : 0) + 4, size);
        const auto out = exercise(*s, {.busy = 1});
        guest::Cpu result(*out);
        const Word first = international ? 8 + 3 * size / 4 : 0;
        require(result.u16(answer) == first && result.u32(visits) == 1 &&
                    result.u32(visits + 4) == official + first * 44, "Empty duty pool");
        require(result.u32(cursor) == draw_table + (international ? 4 : 2), "Empty pool draw order");
    }
}

// A malformed negative bound can leave the scan cycling without
// returning to its first candidate. Match the original budget stop,
// never fabricate a successful selection or silently exit the scan.
void malformed_ranges() {
    struct Busy final : SemanticDependencyDispatch {
        unsigned visits = 0;
        void call(State& s, Word target, Word back) override {
            guest::Cpu c(s);
            require(target == friendly || target == occupied || target == 0x102d23b0, "Scan dependency");
            if (target == occupied) {
                const Word expected = visits < 2 ? visits : 65537;
                require(c.r(4) == official + 44 * expected, "Duty scan order");
                if (++visits > 65536) throw std::logic_error("Missing duty scan checkpoint");
            }
            c.set(3, target == occupied);
            s.pc = back;
        }
    };
    for (bool nations_only : {true, false}) {
        auto s = fixture_input(nations_only ? 2 : 3);
        guest::Cpu c(*s);
        constexpr Word start = 65537;
        if (nations_only) {
            // Reject both the outlying first candidate and country zero.
            const Word base = country + 296 * start;
            s->memory.map(base, 296);
            c.put32(country + 116, 0);
            c.put32(base + 116, 0);
            c.put32(nations + 4, base);
            c.put32(nations, -65536);
        } else {
            c.put32(groups + 4, -65535);
            c.put32(groups + 8, start);
        }
        s->budget = 4096;
        for (bool original : {true, false}) {
            auto test = clone(*s);
            Busy busy;
            try {
                if (original) {
                    bool first = true;
                    while (test->pc != return_sentinel) {
                        if (!officials_manager_reference(*test, 0x102d2930, first))
                            busy.call(*test, test->pc, guest::Cpu(*test).lr());
                        first = false;
                    }
                } else owner::appoint(*test, &busy);
                throw std::logic_error("Unexpected appointment from malformed range");
            } catch (const std::runtime_error& e) {
                if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
            }
            guest::Cpu after(*test);
            require(after.u16(answer) == 0xbabe && (nations_only ? after.r(7) == 0 && !busy.visits : busy.visits > 2),
                    "Malformed range escaped the rejected candidate loop");
        }
    }
}

// Force wide limits without constructing giant tables. Shift the base
// so the one selected row stays mapped, including a negative bound.
enum class Path { international, domestic, absent_league, no_record, last_pick };
void ranges() {
    for (auto route : {Path::international, Path::domestic, Path::absent_league, Path::no_record, Path::last_pick})
        for (int n : {0, 3, -3, 65536, -65536})
            for (bool refill : {false, true}) {
                auto s = fixture_input(route == Path::international ? 2 : 3);
                guest::Cpu c(*s);
                c.put32(competition + 4, 0);
                c.put32(competition + 8, 0);
                c.put32(home + 44, 0);
                c.put32(away + 44, 0);
                const Word selected = n == -65536 ? Word(-65537) : 0;
                if (route == Path::last_pick) {
                    c.put32(competition + 8, country);
                    c.put32(groups + 8, 0u - selected);
                    c.put32(groups + 4, n + 1);
                } else {
                    if (route == Path::absent_league) c.put32(table + 12, 0);
                    if (route == Path::no_record) c.put32(match_row + 20, 0);
                    c.put32(nations, n);
                    c.put32(continent_count, n);
                    c.put32(continent + 8, selected);
                    c.put32(nations + 4, country - 296 * selected);
                    c.put32(object + 12, groups - 260 * selected);
                }
                c.put32(pool_end, draw_table + (refill ? 0 : 128));
                const auto out = exercise(*s);
                if (n == 65536 || n == -65536)
                    require(guest::Cpu(*out).u32(draws) == (route == Path::international ? 2 : 1), "Wide corrections");
            }
}
} // namespace

void check_appointments() {
    two_officials();
    walk();
    international();
    empty_pools();
    malformed_ranges();
    ranges();
    auto s = fixture_input(4);
    const auto run = owner::appoint;
    suite.compare(*s, run, {.reply = Match{}, .change = replace(match_row + 20, competition + 4, 0)});
    suite.compare(*s, run, {.reply = Match{}, .on_write = replace(stack - 0x90 + 0x54, stack - 0x90 + 0x44, 0x80000002)});
    guest::Cpu(*s).put32(object + 12, invalid);
    suite.compare(*s, run, {.reply = Match{}, .fault = true});
}
} // namespace cm::checks::officials_manager

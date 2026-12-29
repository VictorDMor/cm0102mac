#pragma once
#include "records.hpp"
#include "compat/match_attendance/draw.hpp"

namespace cm::aot::stadium {
// Ground scoring shares the attendance pool and its large-bound draw.
// Distances are legacy units. The converted integers remain in the
// caller's frame, including the intermediate comparisons.
struct Ranking {
    match_attendance::Call call;
    Cpu& c;
    match_attendance::Draws draws;
    Word pool, ground, flags, fixture;
    explicit Ranking(State& s, Dispatch* port)
        : call(s, port), c(call.c), draws(call), pool(c.toc(-0x46f0)), ground(c.r(4)), flags(c.r(5)), fixture(c.r(8)) {}
    double factor(Word offset) const { return c.f64(pool + offset); }
    Word truncate(Word slot, double value) {
        call.convert(0, slot, value);
        return c.u32(c.sp() + slot + 4);
    }
    Int separation(Word a, Word b, Word back) {
        c.set({{3, a}, {4, b}});
        call.invoke(0x104b3000, back);
        return Int(c.r(3));
    }
    Word proximity(Word home, Word away) {
        constexpr Word neutral = 100000;
        const Word first = c.u32(home + 0x3c);
        if (!first) return neutral;
        const Word a = c.u32(first + 16);
        c.set(22, a);
        if (!a) return neutral;
        const Word second = c.u32(away + 0x3c);
        if (!second) return neutral;
        const Word b = c.u32(second + 16);
        c.set(20, b);
        if (!b) return neutral;
        const Word site = c.u32(ground + 16);
        c.set(19, site);
        if (!site || c.i32(ground + 4) <= 10000) return neutral;
        c.compare(0, c.i32(ground + 4), 10000);
        const Int between = separation(a, b, 0x104b2990);
        c.set(21, between);
        const Int local = separation(a, site, 0x104b29a0);
        c.set(22, local);
        const Int visitor = separation(b, site, 0x104b29b0);
        if (between < 30) {
            const Int longest = std::max(local, visitor);
            if (longest < 15) return truncate(0x50, factor(0xf8));
            if (longest < 30) return truncate(0x50, factor(0x100));
            if (longest < 50) return truncate(0x50, factor(0x108));
            if (longest < 100) return neutral;
            return truncate(0x50, factor(0x110));
        }
        c.set(4, 0x43300000);
        call.integer(0x48, between);
        call.integer(0x50, local);
        const double midpoint = between / factor(0x118);
        if (local < midpoint) {
            call.integer(0x48, visitor);
            if (visitor < midpoint) return truncate(0x48, factor(0xf8));
        }
        call.integer(0x50, between);
        call.integer(0x48, local);
        const double limit = between / factor(0x120);
        if (local < limit) {
            call.integer(0x48, visitor);
            if (visitor < limit) return neutral;
        }
        return truncate(0x48, factor(0x110));
    }
    Int expectedCrowd() {
        c.set(6, 10000);
        if (!fixture) return 10000;
        c.set(3, c.u32(fixture + 0x1c));
        c.compare_logical(0, fixture, 0);
        call.invoke(0x100c7d00, 0x104b2b40);
        if (std::int8_t(c.r(3))) return 60000;
        const Int a = c.i32(c.u32(fixture + 0x1c) + 8);
        const Int b = c.i32(c.u32(fixture + 0x20) + 8);
        const auto target = venue::domestic_target(a, b);
        c.set(5, Int(Word(a) + Word(b)) > 40000 ? target : b);
        return target;
    }
    Word capacityFit(Word score) {
        const Int expected = expectedCrowd(), seats = c.i32(ground + 4);
        if (seats > expected) {
            call.integer(0x48, score);
            score = truncate(0x50, factor(0x120) * Int(score));
        }
        c.set({{4, Word(seats) ^ 0x80000000u}, {6, Word(expected)}});
        call.integer(0x38, expected);
        call.integer(0x40, seats);
        const double excess = seats - factor(0xb0) * expected;
        if (excess > 0) {
            call.integer(0x38, score);
            return truncate(0x48, Int(score) / (factor(0) + excess / factor(0x128)));
        }
        call.integer(0x40, expected);
        call.integer(0x38, seats);
        for (const auto& [threshold, multiplier] : {std::pair{0x130, 0x88}, {0xa0, 0x130}, {0x138, 0x138}, {0x140, 0x140}}) {
            if (seats < factor(threshold) * expected) {
                call.integer(0x38, score);
                return truncate(0x40, Int(score) * factor(multiplier));
            }
        }
        return score;
    }
    Word randomCapacity() {
        const Int seats = c.i32(ground + 4);
        if (!seats) return 0;
        c.set(26, seats);
        draws.advance(0x104b2e18);
        if (!engine::random::scaled(seats)) return draws.small(seats);
        const auto base = draws.scaled(seats, pool, {0x38, 0x40, 0x48}, true);
        // This caller leaves the product used by the remainder in r4.
        c.set({{19, base}, {4, Word(Int(c.r(7)) / 65535) * 65535}});
        call.invoke(match_attendance::draw_entry, 0x104b2ee0);
        return draws.combine(seats, base, Int(c.r(3)));
    }
    Word run() {
        const Word home = c.r(6), away = c.r(7), countries = c.toc(-0x7b98);
        c.set({{9, countries}, {10, 0x20000}, {23, ground}, {24, flags}, {25, fixture}, {26, 100000},
               {27, draws.salt}, {28, draws.first}, {29, draws.end}, {30, draws.cursor}, {31, pool}});
        const Word england = c.u32(countries) + c.u32(c.toc(-0x7a10)) * 0x128;
        if (ground == c.u32(england + 0x7c)) {
            const auto year = c.u16(c.toc(-0x7b80) + 2);
            c.compare_logical(0, year, 2004);
            if (year < 2004) return 0;
        }
        Word weight = flags & venue::proximity ? proximity(home, away) : 100000;
        c.set(26, weight);
        if (flags & venue::crowd) weight = capacityFit(weight);
        else if (flags & venue::national_ground) {
            weight = randomCapacity();
            c.set(19, weight);
        }
        c.set(26, weight);
        draws.advance(0x104b2f64);
        const Word sample = c.u16(c.u32(draws.cursor)) + c.u32(draws.salt);
        c.set({{4, sample}, {5, 0x43300000}, {6, weight ^ 0x80000000u}});
        call.integer(0x38, weight);
        call.integer(0x40, Int(sample) % 100);
        return truncate(0x48, Int(weight) * (factor(0x80) + (Int(sample) % 100) / factor(0x148)));
    }
};

inline void score(State& s, Dispatch* port) {
    Ranking ranking(s, port);
    Frame frame(ranking.c, 0x104b28c0, 0x90, {.first_gpr = 19});
    ranking.call.finish(frame, ranking.run());
}
} // namespace cm::aot::stadium

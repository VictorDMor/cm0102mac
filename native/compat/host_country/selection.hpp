#pragma once
#include "seed.hpp"

namespace cm::aot::host_country {
struct Nation {
    Cpu& c;
    Word row;
    static constexpr Word stride = 296;
    Word id() const { return c.u32(row + 104); }
    Word continent() const { return c.u32(row + 116); }
    Word ground() const { return c.u32(row + 124); }
    Int reputation() const { return c.i8(row + 287); }
};

// Shortlist up to twenty countries in database order. Both special
// competitions draw independently, so the same country may host both.
inline void replace(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    Calendar list{c, c.r(3)};
    Frame frame(c, 0x1049d800, 0x110, {.first_gpr = 16});
    Stream stream(call, 23);
    const auto base = c.sp() + 0x60;
    const Word count = c.u32(c.toc(-0x7b04));
    Word country = c.u32(c.toc(-0x7b98));
    c.set({{3, c.toc(-0x7a18)}, {4, c.toc(-0x7a10)}, {5, c.toc(-0x7520)}, {6, c.toc(-0x7970)},
           {9, count}, {18, c.toc(-0x7ba8)}, {19, list.base}, {20, c.toc(-0x4738)}, {22, c.toc(-0x473c)},
           {27, c.toc(-0x6b00)}, {28, c.toc(-0x7654)}, {29, c.toc(-0x7ad8)},
           {30, c.toc(-0x6960)}, {31, c.toc(-0x7650)}});
    const auto exceptA = c.r(4), exceptB = c.r(3);
    const auto continents = c.r(5), excluded = c.r(6);
    const auto cupA = c.r(30), cupB = c.r(27), alternating = c.r(29);
    const auto hostA = c.r(31), hostB = c.r(28);
    Word n = 0, scanned = 0;
    for (; Int(scanned) < Int(count) && n < 20; ++scanned, country += Nation::stride) {
        const Nation nation{c, country};
        if (nation.reputation() < 13) continue;
        c.set(10, c.u32(exceptA));
        if (nation.id() == c.r(10)) continue;
        c.set(10, c.u32(exceptB));
        if (nation.id() == c.r(10)) continue;
        c.set(10, c.u32(continents) + c.u32(excluded) * 200);
        if (nation.continent() == c.r(10)) continue;
        c.set(10, base);
        c.put32(base + n * 4, country);
        ++n;
    }
    c.set({{7, country}, {8, scanned}, {21, n}});
    c.compare(0, Int(n), 1);
    if (!n) {
        call.error(0x1049d910, 0x34f, 0x40, 0x38);
        return call.finish(frame, c.toc(-0x7bac));
    }
    Word row = list.rows();
    for (Int i = 0; ; ++i, row += Calendar::stride) {
        c.set({{17, Word(i)}, {20, row}});
        c.compare(0, i, list.size());
        if (i >= list.size()) break;
        const Edition event{c, row};
        const auto competition = event.competition();
        c.set(3, competition);
        if (competition == c.u32(cupA) || competition == c.u32(cupB)) {
            c.set(18, n);
            const Word selected = sampling::bounded(stream.next(0x1049d9ac), Int(n));
            const Nation host{c, c.u32(base + selected * 4)};
            c.set({{3, host.row}, {16, selected}});
            c.put32(event.pair(0), host.id());
        } else if (competition == c.u32(alternating)) {
            const auto a = c.u32(hostA);
            c.set(3, a);
            c.put32(event.pair(0), c.u32(event.pair(0)) == a ? c.u32(hostB) : a);
        }
    }
    call.finish(frame, c.r(3));
}

// The shuffle draws from the whole shortlist at every position, including
// positions already visited. Changing the range changes both hosts and RNG.
inline void renew(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    Calendar list{c, c.r(3)};
    Frame frame(c, 0x1049dba0, 0x180, {.first_gpr = 18});
    Stream stream(call, 21);
    const auto base = c.sp() + 0x60;
    c.set({{3, base}, {4, 0}, {5, 200}, {18, c.toc(-0x7b04)}, {19, 0}, {20, c.toc(-0x473c)},
           {25, c.toc(-0x68c0)}, {26, c.toc(-0x7a4c)}, {27, c.toc(-0x7a30)}, {28, c.toc(-0x7ba8)},
           {29, c.toc(-0x4738)}, {30, c.toc(-0x7a70)}, {31, list.base}});
    call.invoke(0x10778300, 0x1049dbf8);
    const Int count = c.i32(c.r(18));
    Word country = c.u32(c.toc(-0x7b98)), n = 0;
    c.set(6, count);
    Int scanned = 0;
    for (; scanned < count && n < 50; ++scanned, country += Nation::stride) {
        const Nation nation{c, country};
        const Word continent = nation.continent();
        if (!continent || c.u32(continent + 8) != c.u32(c.r(30))) continue;
        if (c.u8(country + 284) != 1 || nation.reputation() <= 7) continue;
        if (!nation.ground() || c.i32(nation.ground() + 4) <= 40000) continue;
        // Each candidate comes from a distinct 296-byte row. The original
        // scans for repeated pointers but can never find one in this prefix.
        c.set({{5, base}, {7, n}, {8, n * 4}, {9, n}, {10, 0}});
        c.put32(base + 4 * n, country);
        ++n;
    }
    c.set({{4, Word(scanned)}, {19, n}, {30, n}});
    c.compare(0, Int(n), 3);
    if (n < 3) {
        call.error(0x1049dd0c, 0x3b5, 0x40, 0x38);
        return call.finish(frame, c.toc(-0x7bac));
    }
    c.set(28, base);
    for (Word i = 0; i < n; ++i) {
        const auto position = base + 4 * i;
        c.set({{18, position}, {29, i}});
        const Int sample = stream.next(0x1049dd94);
        const Word pick = sampling::bounded(sample, Int(n));
        c.set(19, pick);
        const Word other = base + 4 * pick;
        const Word saved = c.u32(position);
        c.set(4, saved);
        c.put32(position, c.u32(other));
        c.put32(other, saved);
    }
    Word row = list.rows(), assigned = 0;
    c.set(4, base);
    for (Int i = 0; ; ++i, row += Calendar::stride) {
        c.set({{5, Word(i)}, {6, assigned}, {7, row}});
        c.compare(0, i, list.size());
        if (i >= list.size()) break;
        if (assigned >= 3) continue;
        const Edition event{c, row};
        const auto competition = event.competition();
        c.set(3, competition);
        if (competition != c.u32(c.r(27)) && competition != c.u32(c.r(26)) && competition != c.u32(c.r(25)))
            continue;
        const Nation host{c, c.u32(base + 4 * assigned++)};
        c.set(3, host.row);
        c.put32(event.pair(0), host.id());
    }
    call.finish(frame, c.r(3));
}
} // namespace cm::aot::host_country

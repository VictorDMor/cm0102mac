namespace counters {
using namespace owner;
constexpr Word manager = fixture + 0x5000, totals = fixture + 0x6000, second = clubs + 584;

auto setup(Word pc) {
    auto s = input(pc, random);
    Cpu c(*s);
    c.put32(toc - 0x7b40, cells + 20);
    c.put32(toc - 0x7b50, cells + 24);
    c.put32(toc - 0x7a10, cells + 28);
    c.put32(toc - 0x7574, cells + 28);
    c.put32(cells + 20, manager);
    c.put32(cells + 24, 3);
    c.put32(cells + 28, 1);
    c.put32(manager + 0xa4c, totals);
    c.put32(object + 4, windows);
    c.put32(object + 12, nations + 296);
    c.put32(clubs + 44, nations);
    c.put32(second + 44, nations + 296);
    c.put32(second + 584 + 44, nations + 296);
    c.put32(clubs, 2);
    c.put32(second, 0);
    c.put32(second + 584, 1);
    for (Word i = 0; i < 3; ++i) c.put32(totals + 16 * i, 0xff7f2345);
    return s;
}

void date(Word pc, Rewrite fn, bool fixed, bool both = false) {
    auto s = setup(pc);
    Cpu c(*s);
    c.set(4, today);
    c.put16(today, 150);
    c.put16(today + 2, 2001);
    c.put8(windows + 14, 255);
    c.put8(windows + 15, 2);
    c.put8(windows + 16, 5);
    Word year = 2001, day = 150;
    const auto make = [&](State& state, Word target, unsigned i) {
        Cpu in(state);
        const Word out = in.r(3);
        if (i == 1) {
            require(target == 0x107156f0 && in.r(4) == (fixed ? 20u : 2u) && in.r(6) == (fixed ? 1998u : 2001u) &&
                    in.r(5) == 5 && in.r(7) == Word(-1), "Counter reset date");
        } else {
            require(i == 2 && !fixed && target == 0x10717b20 && in.r(5) == 1, "Previous day");
        }
        in.put16(out, i == 1 && !fixed ? day + 1 : day);
        in.put16(out + 2, fixed ? 1998 : year);
        in.put32(out + 4, 0x12444521);
        return out;
    };
    auto hit = suite.runCase(*s, fn, make);
    Cpu got(*hit);
    const Word expected = both ? 0x2345 : 0x7f2345;
    require(got.u32(totals) == expected && got.u32(totals + 16) == expected &&
            got.u32(totals + 32) == 0xff7f2345, "Club IDs and adjacent counters");
    auto edited = suite.compare(*s, fn, {.reply = make, .on_write = replace(totals, cells + 24, 2)});
    require(Cpu(*edited).u8(totals + 16) == 255, "Reload club count after resetting a record");
    day = 149;
    suite.runCase(*s, fn, make);
    day = 150;
    year = 2000;
    auto other = suite.runCase(*s, fn, make);
    require(Cpu(*other).u32(totals) == (fixed ? expected : 0xff7f2345), "Year matters only for window dates");
    year = 2001;
    c.put32(cells + 24, -1);
    suite.runCase(*s, fn, make);
    c.put32(cells + 24, 3);
    c.put32(manager + 0xa4c, missing);
    suite.compare(*s, fn, {.reply = make, .fault = true});
}

void notification(Word pc, Rewrite fn, bool split = false) {
    auto s = setup(pc);
    Cpu c(*s);
    c.set(4, marked);
    c.put32(marked + 8, 1);
    auto hit = suite.runCase(*s, fn);
    require(Cpu(*hit).u32(totals) == 0x007f2345, "Unsigned byte counter wraps");
    c.put8(marked + 55, 0x80);
    auto other = suite.runCase(*s, fn);
    require(Cpu(*other).u32(totals) == (split ? 0xff802345 : 0x007f2345), "Offer category");
    auto edited = suite.compare(*s, fn, {.change = replace(second, manager + 0xa4c, totals + 16)});
    require(Cpu(*edited).u32(totals) == 0xff7f2345, "Reload counters after reading club ID");
    c.put32(second + 44, nations);
    suite.runCase(*s, fn);
    c.put32(second + 44, 0);
    suite.runCase(*s, fn);
    c.put32(cells + 12, missing);
    suite.compare(*s, fn, {.fault = true});
}

void check() {
    date(0x105bd720, resetCounters<argentina>, false);
    date(0x105bf180, resetCounters<england>, true);
    date(0x105bf730, resetCounters<france>, false, true);
    date(0x106bdd90, resetCounters<ireland>, true);
    notification(0x105bd830, countTransfer<argentina>);
    notification(0x105bf120, countTransfer<england>);
    notification(0x105bf850, countTransfer<france>, true);
    notification(0x106bde60, countTransfer<ireland>);
}
} // namespace counters

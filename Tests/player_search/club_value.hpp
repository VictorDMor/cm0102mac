namespace club_value {
using namespace owner;
constexpr Word division = clubs + 584, previous = division + 108, table = previous + 108,
               output = table + 64, supplied = output + 4;

void setup(Cpu& c) {
    c.set({{3, clubs}, {4, output}, {5, 0}});
    c.put32(toc - 0x7ab8, cells + 12);
    c.put32(toc - 0x7b5c, cells + 16);
    c.put32(toc - 0x7bbc, cells + 20);
    c.put32(cells + 12, staff);
    c.put32(cells + 16, table);
    c.put32(cells + 20, previous);
    c.put32(clubs + 12, 2000);
    c.put32(clubs + 20, -1);
    c.put32(clubs + 48, division);
    c.put16(clubs + 492, 6000);
    c.put8(clubs + 573, 1);
    c.put32(division, 1);
    c.put16(division + 24, 12);
    c.put16(previous + 24, 10);
    c.put32(table + 4, 1);
    c.put_f64(constants + 24, 1.1);
    c.put_f64(constants + 32, 1.05);
    c.put_f64(constants + 112, 1);
    constexpr double scales[]{0.43, 430, 4.75, 8250, 7500, 2.5, 5000, 1.6, 1.5, 20, 1.35, 1.025, 1.0125};
    for (Word i = 0; i < std::size(scales); ++i) c.put_f64(constants + 168 + 8 * i, scales[i]);
}

Reply answers(Int status, Int change, bool account = true) {
    return [=](State&, Word target, unsigned) {
        if (target == 0x100c9070) return Word(status);
        if (target == 0x10103510) return account ? staff : 0u;
        require(target == 0x100f55b0, "Financial change");
        return Word(change);
    };
}

void check() {
    auto s = input(0x102fd640);
    Cpu c(*s);
    setup(c);
    c.set(5, supplied);
    for (Int score : {-32768, -4011, 0, 3000, 3001, 5000, 5001, 7000, 7001, 9000, 9001, 32767}) {
        c.put16(supplied, score);
        for (Word pro : {0, 1}) {
            c.put8(clubs + 573, pro);
            auto out = runCase(*s, clubValue);
            Cpu result(*out);
            require(result.i32(output) == (pro ? score : score / 2) &&
                    Int(result.r(3)) >= 500, "Supplied rating");
        }
    }
    c.set(4, 0);
    runCase(*s, clubValue);
    // Absent, inactive and active divisions exercise the three separate
    // lookups. Test both sides of every financial min/max crossover.
    for (Int i = 0; i < 5; ++i) {
        setup(c);
        if (!i) c.put32(clubs + 48, 0);
        if (i == 1) c.put32(table + 4, 0);
        if (i == 2) {
            c.put32(clubs + 12, 18000);
            c.put32(clubs + 20, 0);
            c.put16(previous + 24, 19);
            c.put16(division + 24, 17);
        }
        if (i == 3) {
            c.put32(clubs + 12, 30000);
            c.put32(clubs + 20, 0);
            c.put16(clubs + 492, 9000);
        }
        if (i == 4) {
            c.put16(clubs + 492, -3500);
            c.put16(division + 24, -9);
            c.put8(clubs + 573, 0);
        }
        for (Int status : {15, 16, 19, 20, 34, 56}) {
            for (Int change : {-3, -2, -1, 0, 1, 2, 3}) runCase(*s, clubValue, answers(status, change));
            runCase(*s, clubValue, answers(status, 1, false));
        }
    }
    // The weighted sum is -15. Truncating to zero must carry out of
    // the arithmetic right shift followed by the carry adjustment.
    setup(c);
    c.put32(clubs + 12, 1000);
    c.put16(clubs + 492, -1);
    c.put32(clubs + 48, 0);
    suite.compare(*s, clubValue, {.reply = answers(20, 0), .change = [](State& state, Effects& changes,
                                                                          Word address, unsigned) {
        if (changes.mutated || address != clubs + 573) return;
        require(!Cpu(state).r(28) && state.r<1>(guest::reg::xer_ca) == 1, "Negative rating rounding");
        changes.mutated = true;
        Cpu(state).put8(clubs + 573, 0);
    }});
    setup(c);
    suite.compare(*s, clubValue, {.reply = answers(20, -2), .change = replace(clubs + 48, clubs + 48, 0)});
    suite.compare(*s, clubValue, {.reply = answers(12, 0), .change = replace(table + 4, table + 4, 0)});
    s->wr<1>(1308, 1);
    c.put32(clubs + 12, 2001);
    suite.compare(*s, clubValue, {.trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.set(4, missing);
    suite.compare(*s, clubValue, {.reply = answers(20, 1), .fault = true});
    c.set(5, missing);
    suite.compare(*s, clubValue, {.fault = true});
}
} // namespace club_value

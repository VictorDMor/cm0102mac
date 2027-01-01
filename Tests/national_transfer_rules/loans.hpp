namespace loans {
using namespace owner;
constexpr Word tier = fixture + 0x5000, other = clubs + 584, output = fixture + 0x5400,
               pool = fixture + 0x5800, scale = fixture + 0x5900, manager = fixture + 0x6100,
               totals = fixture + 0x7000, divisions = fixture + 0x7800, stats = fixture + 0x8000;
struct Scenario {
    std::unique_ptr<State> s;
    Cpu c;
    Rewrite fn;
    Word slot = 0, primary = contracts, second = contracts;
    bool human = false;
    unsigned requests = 0;
    double rating = 5;

    Scenario(Word pc, Rewrite fn) : s(input(pc, random)), c(*s), fn(fn) {
        c.set({{4, clubs}, {5, staff}, {6, output}, {7, marked}});
        c.put32(object + 4, windows);
        c.put32(object + 12, nations);
        c.put8(nations + 277, 0x8a);
        c.put8(clubs + 571, 0x90);
        c.put32(contracts + 4, 1);
        c.put32(staff + 20, 6789);
        c.put32(clubs + 48, tier);
        c.put32(other + 48, tier + 108);
        c.put32(tier, 1);
        for (int offset = -0x4368; offset <= -0x4124; offset += 4) c.put32(toc + offset, pool);
        c.put32(toc - 0x4338, scale);
        c.put32(scale, std::bit_cast<Word>(1.25f));
        c.put32(scale + 4, std::bit_cast<Word>(5.0f));
        c.put32(toc - 0x7b78, cells + 24);
        c.put32(toc - 0x7be4, cells + 28);
        c.put32(cells + 28, 10);
        c.put32(toc - 0x7b40, cells + 32);
        c.put32(cells + 32, manager);
        c.put32(manager + 0xa4c, totals);
        c.put32(toc - 0x7bbc, cells + 36);
        c.put32(cells + 36, divisions);
        c.put8(divisions + 108 + 106, 0x8a);
        c.put32(toc - 0x7b3c, cells + 40);
        c.put32(cells + 40, stats);
        for (int offset : {-0x67a0, -0x67c0}) c.put32(toc + offset, cells + 44);
        for (Word i = 0; i < 5; ++i) {
            c.put32(toc - 0x6760 - 4 * i, cells + 44 + 4 * i);
            c.put32(cells + 44 + 4 * i, i + 1);
        }
    }
    Word answer(State& state, Word target, unsigned i) {
        Cpu in(state);
        if (i == 1) requests = 0;
        switch (target) {
        case 0x105c4d10:
            require(in.r(3) == object && in.r(4) == today && !in.r(5), "Loan window");
            return 0x100 + (slot < 2);
        case 0x105c4a70:
            require(in.r(3) == object && in.r(4) == today, "Italian loan period");
            return 0x100 + (in.r(5) == windows + 12 * slot);
        case 0x10168a00:
            require(in.r(3) == nations && in.r(5) == 100 && in.r(6) == 2, "Loan nation");
            in.put32(in.r(4), 0xa0b0c0d0);
            return in.r(4);
        case 0x10727890:
            require(in.r(3) == output && in.r(4) >= pool && in.r(4) < pool + 512, "Loan refusal");
            in.put32(output, in.r(4));
            return output;
        case 0x1014c2e0:
            require(in.r(3) == clubs && in.r(4) == 1 && in.r(5) == 1 && !in.r(6) && !in.r(7), "Finnish manager");
            return 0x100 + human;
        case 0x10082f20:
            require(in.r(3) == contracts, "Primary contract manager");
            if (in.r(4) == c.r(5)) return requests++ ? second : primary;
            return in.u32(in.r(4) + 4);
        case 0x10083110:
            require(in.r(3) == contracts && in.r(4) != c.r(5), "Squad loan");
            return in.u32(in.r(4) + 8);
        case 0x10303560:
            require(in.r(3) == stats && in.r(4) == 6789 && in.r(5) == 2 && in.r(6) == 1 && in.f(1) == 1.25, "Spain stats");
            in.set_f(1, rating);
            return stats;
        default: throw std::runtime_error(hex_address(target));
        }
    }
    Reply reply() {
        return [this](State& state, Word target, unsigned i) { return answer(state, target, i); };
    }
    void check(Word reason = 0, bool silent = false) {
        auto run = [&] {
            auto out = suite.runCase(*s, fn, reply());
            Cpu got(*out);
            require(got.r(3) == (!reason && !silent) && got.u16(marked) == (c.r(7) ? reason : 0) &&
                    bool(got.u32(output)) == (reason && c.r(6)), "Loan outcome " + hex_address(s->pc));
        };
        run();
        if (reason) {
            c.set({{6, 0}, {7, 0}});
            run();
            c.set({{6, output}, {7, marked}});
        }
    }
    void probes() {
        auto changed = suite.compare(*s, fn, {.reply = reply(), .on_write = replace(stack + 8, stack - 4, 0x11223344)});
        require(Cpu(*changed).r(31) == 0x11223344, "Live saved register");
        c.set(1, missing);
        suite.compare(*s, fn, {.reply = reply(), .fault = true});
    }
    void window() {
        slot = 2;
        check(9);
        slot = 0;
        if (fn == windowLoan<finland>) {
            for (int day : {-1, 89, 90, 300, 301}) {
                c.put16(today, day);
                check(0, day < 90 || day > 300);
            }
            human = true;
            check();
            c.set(4, 0);
        } else if (fn == windowLoan<usa> || fn == windowLoan<turkey>) {
            primary = 0;
            check();
            primary = contracts;
        }
        check();
        probes();
    }
    void squad(bool english) {
        // Loan-free, missing primary, club-owned, then visiting players.
        for (Word i = 1; i <= 6; ++i) {
            const Word member = staff + 112 * i, record = contracts + 112 * i;
            c.put32(member, i);
            c.put32(member + 4, i == 2 ? 0 : record);
            c.put32(member + 8, i == 1 ? 0 : contracts);
            c.put32(record + 4, i == 3 ? 0 : 1);
            c.put32(clubs + 152 + 4 * i, member);
        }
        check(english ? 38 : 37);
        if (english) {
            c.put32(staff, 10);
            check();
            c.put32(staff, 0);
            c.set(5, 0);
            check(38);
            c.set(5, staff);
            c.put32(clubs + 152 + 4 * 5, 0);
            c.put32(clubs + 152 + 4 * 6, 0);
            check(38); // Exactly two count against the one-loan ceiling.
            c.put32(clubs + 152 + 4 * 4, 0);
        } else {
            c.put32(staff + 112 * 6, 10);
        }
        check();
    }
    void italyCases() {
        slot = 2;
        check(9);
        slot = 1;
        c.put32(clubs + 48, 0);
        check();
        slot = 0;
        c.put32(clubs + 48, tier);
        for (Word id = 1; id <= 6; ++id) {
            c.put32(tier, id);
            check();
        }
        c.put32(tier, 1);
        squad(false);
        probes();
    }
    void limits() {
        const bool english = fn == limitedLoan<england>, irish = fn == limitedLoan<ireland>,
                   spanish = fn == limitedLoan<spain>;
        if (spanish) {
            slot = 2;
            check(9);
            slot = 0;
        }
        primary = 0;
        check();
        primary = contracts;
        check();
        // The second lookup is dereferenced without another null test.
        second = 0;
        suite.compare(*s, fn, {.reply = reply(), .fault = true});
        s->memory.map(0, 128);
        check();
        second = contracts;
        c.put32(clubs + 48, 0);
        c.put32(other + 48, 0);
        check(irish ? 29 : 0);
        c.put32(clubs + 48, tier);
        c.put32(other + 48, tier);
        c.put32(tier, 2);
        check(irish ? 29 : 0);
        c.put32(tier, 1);
        check(spanish ? 0 : 29);
        if (spanish) {
            for (double value : {std::nextafter(5.0, 4.0), 5.0, std::nextafter(5.0, 6.0),
                                 std::numeric_limits<double>::quiet_NaN()}) {
                rating = value;
                check(value > 5 ? 31 : 0);
            }
        }
        if (english || irish) {
            c.put32(other + 48, 0);
            c.put8(totals, 5);
            check(30);
            primary = 0;
            check(irish ? 30 : 0);
            primary = contracts;
            c.put8(totals, 4);
            check();

            // Observe the club-ID load and replace the global manager
            // with a full table. Only England has yet to read the cell.
            constexpr Word replacement = fixture + 0x7100;
            c.put32(replacement + 0xa4c, totals + 16);
            c.put8(totals + 16, 5);
            auto out = suite.compare(*s, fn, {.reply = reply(), .change = replace(clubs, cells + 32, replacement)});
            require(Cpu(*out).r(3) == irish && Cpu(*out).u16(marked) == (irish ? 0 : 30), "Loan counter read order");
        }
        if (english) {
            squad(true);
            slot = 2;
            check(9);
        }
        probes();
    }
};
void check() {
    for (Word pc : {0x106bd100, 0x106bd8e0, 0x106be630}) {
        auto s = input(pc, random);
        Cpu(*s).set({{1, missing}, {2, missing}, {3, missing}, {4, missing}, {5, missing}, {6, missing}, {7, missing}});
        auto out = suite.runCase(*s, unrestrictedLoan);
        require(Cpu(*out).r(3) == 1, "Unconditional loan");
        Cpu(*s).set({{3, 1}, {4, 0}, {5, 0}, {6, 0}, {7, 0}});
        suite.runCase(*s, unrestrictedLoan);
    }
    for (Word pc : {0x105beb00, 0x106be320, 0x106bf070}) {
        Scenario f(pc, rememberLoan);
        f.check();
        f.primary = 0;
        f.check();
        f.probes();
    }
    Scenario(0x106bcdd0, windowLoan<australia>).window();
    Scenario(0x105bfc70, windowLoan<france>).window();
    Scenario(0x105c0fc0, windowLoan<holland>).window();
    Scenario(0x105c26b0, windowLoan<norway>).window();
    Scenario(0x106be920, windowLoan<russia>).window();
    Scenario(0x106bd340, windowLoan<finland>).window();
    Scenario(0x106bed00, windowLoan<turkey>).window();
    Scenario(0x105e04a0, windowLoan<usa>).window();
    Scenario(0x105bee30, limitedLoan<england>).limits();
    Scenario(0x106bdc20, limitedLoan<ireland>).limits();
    Scenario(0x105c15f0, limitedLoan<italy>).italyCases();
    Scenario(0x105c3690, limitedLoan<scotland>).limits();
    Scenario(0x105c3af0, limitedLoan<spain>).limits();
}
} // namespace loans

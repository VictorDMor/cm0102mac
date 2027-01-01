constexpr Word parent = fixture + 0x13c00, rewardTable = parent + 128;

auto leagueInput(Word root) {
    auto s = finalInput(root);
    Cpu c(*s);
    c.set({{5, league}, {6, 0x12000064}});
    c.put32(league, 0);
    c.put32(league + 28, Word(-1));
    c.put16(league + 60, 2);
    c.put16(league + 62, 20);
    c.put32(team(1) + 8, 10000);
    c.put32(team(1) + 16, 10499);
    c.put32(toc - 0x7bbc, rewardTable);
    c.put32(rewardTable, parent);
    c.put16(parent + 24, 17);
    c.put_f64(RandomPool::factors, 0.33);
    for (Word offset : {8, 10, 12}) c.put16(profile + offset, 7539 + offset);
    return s;
}
void divisionChecks() {
    for (bool up : {true, false}) {
        auto s = leagueInput(up ? 0x103822e0 : 0x10382e50);
        Cpu c(*s);
        const auto fn = up ? owner::promotion : owner::relegation;
        const Word code = up ? 8 : 9;
        auto run = [&](FinalService services = {}) {
            return suite.compare(*s, fn, {.reply = services, .repeat_unobserved = true});
        };
        auto stops = [&](unsigned count) {
            for (unsigned i = 1; i <= count; ++i) suite.compare(*s, fn, {.reply = FinalService{}, .stop_at = i});
        };
        stops(up ? 12 : 11);
        auto first = run();
        Cpu o(*first);
        logged(o, 0, coach(1), code, 1);
        logged(o, 1, coach(0), code, 1);
        require(o.u32(logRows) == 2 && o.u8(clubNote + 8) == code && !o.u32(clubNote + 12),
                "Promotion and relegation histories");
        require(o.i16(team(1) + 492) == (up ? 1700 : 750) && o.u32(team(1) + 16) == (up ? 10629 : 10499) &&
                o.i32(adjusted) == (up ? 15 : -15) && o.u32(reviewed) == 1, "Club and squad changes");
        require(o.u32(totals + 192) == (up ? 32500 : 0) && o.u32(totals + 196) == (up ? 32600 : 100) &&
                    o.u32(totals + 212) == (up ? 32500 : 0), "Promotion points");
        suite.compare(*s, fn, {.reply = FinalService{}, .change = replace(team(1) + 144, team(1) + 128, 0)});
        run({.gate = 0});
        run({.noContract = true});
        run({.unrelated = true});
        c.put32(shortlist + 16, 1);
        run();
        c.put32(shortlist + 16, 5);
        c.put32(contract + 64, 300);
        run();
        c.put32(contract + 64, 301);
        c.put32(active + 16, 0);
        run();
        c.put32(active + 16, transferOffice);
        c.put8(contract + 76, 90);
        for (Word kind : {0, 1, 2, 3, 4, 5, 6, 15}) {
            c.put8(contract + 96, 0xf0 + kind);
            auto changed = run();
            Cpu checked(*changed);
            const bool review = up ? (kind && kind < 4) || kind == 5 : kind == 1 || kind == 2;
            require(checked.u32(reviewed) == review && checked.i8(contract + 76) == (up ? 100 : 90),
                    "Contract type controls the review");
            const auto ratio = up || !kind || kind > 5 ? 1 : (kind <= 2 ? 0.9 : 0.95);
            for (Word offset : {8, 10, 12})
                require(checked.i16(profile + offset) == int((7539 + offset) * ratio), "Relegation reputation");
            if (!up && kind >= 1 && kind <= 5) run({.removeProfile = true});
        }
        c.put8(contract + 96, 2);
        for (Word initial : {0, 1500, 8000, 10000, 11234, 32767}) {
            c.put16(team(1) + 492, initial);
            for (Word j : {40, 42, 44}) c.put16(employer + j, initial);
            run();
        }
        if (up) {
            run({.result = 0});
            c.put8(league + 66, 2);
            c.put32(league + 28, 0);
            for (Word offset : {40, 42, 44}) c.put16(employer + offset, 0);
            for (Word pct : {0, 50, 100, 127, 128, 255}) {
                c.set(6, pct);
                auto awarded = run();
                Cpu r(*awarded);
                require(r.i16(employer + 42) == 6800 && r.i32(totals + 192) == 325 * std::int8_t(pct),
                        "Use the linked level for reputation and original level for points");
            }
            c.put32(rewardTable, 0);
            c.put32(team(1) + 16, 10500);
            run();
            c.put32(team(1) + 16, 150000);
            run();
            c.put32(table, 0);
            suite.compare(*s, fn, {.reply = FinalService{}, .fault = true, .repeat_unobserved = true});
            // With the low page mapped the same read can finish.
            s->memory.map(0, 0x1000);
            run();
            c.put32(table, league);
        }
        c.put32(coach(1) + 28, 0);
        c.put32(team(1) + 128, 0);
        run();
        c.put32(team(1) + 144, 0);
        c.put32(team(1) + 156, 0);
        run();
        c.set(5, missing);
        suite.compare(*s, fn, {.reply = FinalService{}, .fault = true, .repeat_unobserved = true});
        c.set(5, 0);
        stops(4);
        run();
        c.set(4, 0);
        run();
    }
}

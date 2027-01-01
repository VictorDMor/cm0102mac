void championChecks() {
    auto s = leagueInput(0x10381b70);
    Cpu c(*s);
    constexpr Word ground = fixture + 0x13d00;
    c.put32(team(1) + 48, league);
    c.put32(team(1) + 60, ground);
    c.put32(ground + 12, 119999);
    c.put32(toc - 0x4d9c, rewardTable);
    c.put_f32(rewardTable, 6.5);
    c.put32(toc - 0x7b3c, active + 20);
    c.put32(active + 20, stats);
    c.put_f64(stats, 13);
    constexpr auto fn = owner::winLeague;
    auto run = [&](FinalService service = {}) {
        return suite.compare(*s, fn, {.reply = service, .repeat_unobserved = true});
    };
    auto stops = [&](unsigned count) {
        for (unsigned i = 1; i <= count; ++i) suite.compare(*s, fn, {.reply = FinalService{}, .stop_at = i});
    };
    stops(16);
    auto title = run();
    Cpu o(*title);
    require(o.u32(team(1) + 16) == 10759 && o.u32(ground + 12) == 120824 && o.u16(team(1) + 492) == 1950,
            "Check attendance and ground thresholds before the increase");
    require(o.u16(totals + 146) == 1 && o.u32(totals + 192) == 65000 && o.u32(totals + 196) == 65100 &&
            o.u32(totals + 212) == 65000 && o.u32(totals + 216) == 100, "League manager points");
    logged(o, 0, coach(1), 5, 1);
    logged(o, 1, coach(0), 5, 1);
    logged(o, 2, coach(5), 5, 1);
    require(o.u32(logRows) == 3 && o.u8(clubNote + 8) == 5, "Champion notes");
    suite.compare(*s, fn, {.reply = FinalService{}, .change = replace(team(1) + 144, team(1) + 128, 0)});
    run({.noContract = true});
    run({.result = 0});
    run({.unrelated = true});
    run({.gate = 0});
    c.put32(active + 16, 0);
    run();
    c.put32(active + 16, transferOffice);
    c.put32(contract + 64, 300);
    run();
    c.put32(contract + 64, 301);
    c.put32(shortlist + 16, 3);
    run();
    c.put32(shortlist + 16, 5);
    c.put8(league + 66, 0);
    for (Word initial : {0x8000, 6400, 6500, 9000, 9999, 32767}) {
        c.put16(team(1) + 492, initial);
        for (Word field : {40, 42, 44}) c.put16(employer + field, initial);
        run();
    }
    c.put16(league + 24, 21);
    c.put16(team(1) + 492, 9999);
    run();
    for (Word level : {3, 4, 12, 13}) {
        c.put16(league + 24, level);
        auto result = run();
        require(Cpu(*result).u32(notified) == (level > 12 ? 10 : level > 3 ? 2 : 0), "League press thresholds");
    }
    c.put32(press, 0);
    c.put32(ground + 12, 120000);
    c.put32(team(1) + 16, 10500);
    run();
    c.put32(team(1) + 16, 150000);
    run();
    c.put32(team(1) + 60, 0);
    run();
    c.put32(team(1) + 48, 0);
    c.put8(contract + 76, -128);
    for (Word clubs : {2, 16, 18, 20, 21, 51}) for (Word rounds : {1, 2, 3}) {
        c.put16(league + 62, clubs);
        c.put16(league + 60, rounds);
        const int cutoff = int(0.33 * (clubs - 1) * rounds);
        for (int delta : {0, 1}) {
            c.put_f64(stats, cutoff + delta);
            auto result = run();
            Cpu r(*result);
            require(r.u32(logRows) == Word(2 + delta) && r.u32(adjusted) == (delta ? 20 : 10) &&
                    r.i8(contract + 76) == (delta ? -28 : -78) && r.u32(reviewed) == Word(delta),
                    "Strict title cutoff and smaller squad reward");
        }
    }
    c.put_f64(stats, 0);
    c.put8(contract + 76, 51);
    stops(9);
    run();
    run({.noContract = true});
    c.put32(coach(5) + 36, team(0));
    c.put32(team(1) + 128, 0);
    c.put32(coach(1) + 28, 0);
    run();
    c.put32(team(1) + 144, 0);
    c.put32(team(1) + 156, 0);
    run();
    c.put32(table, 0);
    stops(4);
    run();
    c.set(5, missing);
    suite.compare(*s, fn, {.reply = FinalService{}, .fault = true, .repeat_unobserved = true});
    c.set(5, 0);
    stops(4);
    run();
    c.set(4, 0);
    run();
}

// Collect ratings through the real Russian competition filter and match
// scanner. There is one eligible player per league and no injected totals.
void russianGames(const State& base, Word year) {
    constexpr Word group = address(owner::russia.id);
    constexpr Word players[] = {3406, 9795};
    constexpr Word fixture = world_scratch + 0x5000, report = fixture + 256;
    auto s = clone(base);
    Cpu c(*s);
    const Word today = c.toc(-0x7b80), table = c.u32(group + 12), prizes = c.u32(group + 4);
    const Word leagues = c.u32(c.toc(-0x7b5c)), staff = c.u32(c.toc(-0x7be0));
    const Word index = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    require(table && c.u8(table + 12) == 3 && c.u16(table + 14) == 2001 && !c.u32(table + 4),
            "New empty Russian ratings for April");
    c.put32(c.u32(c.u32(c.toc(-0x7bb4)) + 8) + 4 * owner::russia.id, group);
    c.put16(today + 2, year);
    c.put16(today, 119);
    c.put16(table + 14, year);
    for (Word side : {0, 1})
        for (Word i = 0; i < 20; ++i) c.put8(report + side * 0x664 + 404 + i * 76 + 29, -5);
    for (Word i : {0, 1}) {
        const Word id = players[i], club = c.u32(staff + id * 112 + 36);
        const Word division = c.u32(club + 48), season = world_scratch + 0x6000 + 0x200 * i;
        require(c.u32(division) == 176 + i, "Russian division");
        c.put64(index + id * 8, ~0ull);
        c.put32(leagues + 4 * (176 + i), season);
        c.put32(season + 4, division);
        c.put16(season + 62, 1);
        c.put8(season + 67, 2);
        c.put32(season + 176, season + 256);
        c.put32(season + 256, club);
    }
    World world(*s, WorldRules::play);
    Cpu out(world.state());
    AwardHistory history;
    Word published = 0;
    // Follow the calendar from April through the following April. The
    // shared daily transition isolates month end from the November cup
    // and annual elections. Other cases jump to a later April on load.
    for (Word step = 0; step < (year == 2001 ? 13u : 1u); ++step) {
        const Word month = (3 + step) % 12, stamp = year + (3 + step) / 12;
        const bool due = month >= 3 && month <= 10 && month != 5;
        require(out.u8(table + 12) == month && out.u16(table + 14) == stamp, "Current Russian month");
        for (Word i : {0, 1}) {
            for (Word game = 0; game < 3; ++game) {
                world.invoke_with(0x106b4bd0, {group, fixture, report}, {}, [&](State& state, auto call) {
                    Cpu cpu(state);
                    cpu.put16(today, monthEnds[month]);
                    cpu.put16(today + 2, stamp);
                    cpu.put32(fixture + 20, cpu.u32(cpu.u32(prizes + 12 + i * 12) + 12));
                    cpu.put32(report + 404, players[i]);
                    cpu.put8(report + 404 + 29, 0);
                    cpu.put8(report + 404 + 53, 9 - i);
                    return call();
                });
            }
            require(out.u32(table + 4) == i + 1 && out.u8(out.u32(table) + i * 12 + 10) == 3,
                    "Three rated matches per division");
        }
        if (!step && year == 2001) {
            monthArchive(world.state(), owner::russia, true);
            monthArchive(world.state(), owner::russia, false);
        }
        const ExpectedCalls selector{0x106b4da0, 1};
        if (!step) history.invoke(world, 0x106b4c40, {group, today});
        else if (due) history.invoke(world, 0x10444490, {group, today}, AwardHistory::Access::append, selector);
        else world.invoke_with(0x10444490, {group, today}, {}, [](State&, auto call) { return call(); }, selector);
        if (due) {
            for (Word i : {0, 1}) {
                const Word award = out.u32(prizes + 12 + 12 * i), slot = award + 32 + 12 * (month - 3);
                require(out.u32(slot) == players[i] && out.u16(slot + 10) == stamp &&
                        history.word(published + 16 + 60 * i) == 341 + 3 * i, "Russian prize and history");
                if (step == 12) require(out.u32(slot + 12) == Word(-1), "No winner carried into a new May");
            }
            published += 120;
        }
        require(history.size() == published && !out.u32(table + 4) && out.u8(table + 12) == (month + 1) % 12,
                "Russian season, June break and winter reset");
        if (!step) world.invoke(0x106b4c40, {group, today});
    }
    world.compare("Russian monthly publication and no repeated award");
    std::cout << "Russia from April " << year << " prize records " << published / 60 << '\n';
}

void playChecks(State& initial) {
    Cpu c(initial);
    const Word date = c.toc(-0x7b80);
    c.put16(date + 2, 2001);
    c.put8(date + 4, 0);
    c.put16(date, 181); // July 1
    {
        World w(initial, WorldRules::play);
        build(w, {owner::england, owner::englandAwards});
        build(w, {owner::scotland, owner::scotlandAwards});
        build(w, {owner::germany, owner::germanyAwards});
        build(w, {owner::poland, owner::polandAwards});
        w.compare("Monthly tables and junior controls");
        ages(w.state(), WorldRules::play);
        germanDivisions(w.state(), false, WorldRules::play);
        germanDivisions(w.state(), true, WorldRules::play);
        polishTurnover(w.state(), WorldRules::play);
        monthArchive(w.state(), owner::poland, true);
        monthArchive(w.state(), owner::poland, false);
    }
    c.put16(date, 90); // April 1
    World w(initial, WorldRules::play);
    build(w, {owner::russia, owner::russiaAwards});
    w.compare("Russian monthly table");
    for (Word year : {2001, 2002, 2006}) russianGames(w.state(), year);
}

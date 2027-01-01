constexpr Word division = fixture + 0x9800, table = fixture + 0xa000, league = fixture + 0xb000,
               rows = fixture + 0xb800, clubs = fixture + 0xc000, people = fixture + 0xe000, order = fixture + 0xf000;
constexpr Word team(Word i) { return clubs + i * 584; }
constexpr Word coach(Word i) { return people + i * 112; }
constexpr Word season(Word i) { return totals + i * 220; }

auto standings(Word root, Word n) {
    auto s = input(root);
    Cpu c(*s);
    c.put32(toc - 0x7b5c, division);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x4da0, order);
    c.put32(toc - 0x7b48, division + 4);
    c.put32(division, table);
    c.put32(division + 4, object);
    c.put32(table + 8, league);
    c.put16(league + 62, n);
    c.put8(league + 67, 2);
    c.put32(league + 176, rows);
    for (Word i = 0; i < n; ++i) {
        c.put32(list + i * 4, team(i));
        c.put32(rows + i * 68, team(i));
        c.put32(team(i) + 144, coach(i));
        c.put32(coach(i) + 36, team(i));
        dates(c, coach(i) + 76, 29, 2002);
        c.put16(season(i) + 148, 10);
        c.put32(season(i) + 196, 100 - i);
        c.put32(season(i) + 216, 100 - i);
    }
    if (root == 0x10389580) c.set({{3, list}, {4, list + 4}});
    else if (root == 0x103889e0) c.set(4, 2);
    else c.set({{4, list}, {5, n | 0x230000}});
    return s;
}

Word rankings(State& s, Word target, unsigned i) {
    Cpu c(s);
    if (target == 0x10717cb0) {
        require(c.r(4) == today && (c.r(5) == 28 || c.r(5) == 2), "Weeks before the prize");
        dates(c, c.r(3), 30, 2002);
        return c.r(3);
    }
    if (target == 0x10768300) {
        require(c.r(3) == list && c.r(4) == c.u16(league + 62) && c.r(5) == 4 && c.r(6) == order, "Sort club pointers");
        return 0;
    }
    if (target == 0x103883d0) {
        const Word index = (c.r(4) - people) / 112;
        require(c.r(3) == object && index < 12 && c.r(4) == coach(index) && c.r(5) == 1, "Standing lookup");
        return c.u8(coach(index) + 107) == 5 ? 0u : season(index);
    }
    return service(s, target, i);
}

void rankingChecks() {
    auto inspect = [](State& s, Rewrite fn, unsigned stops) {
        auto result = suite.compare(s, fn, {.reply = rankings, .repeat_unobserved = true});
        for (unsigned i = 1; i <= stops; ++i) suite.compare(s, fn, {.reply = rankings, .stop_at = i});
        return result;
    };
    for (Word mask : {0, 1, 2, 3, 4}) {
        auto s = standings(0x10389580, 2);
        Cpu c(*s);
        for (Word i = 0; i < 2; ++i) {
            if (mask == 4) c.put8(coach(i) + 107, 5);
            else if (!(mask & (1u << i))) c.put32(team(i) + 144, 0);
        }
        const auto result = inspect(*s, owner::compareManagers, mask == 3 ? 2 : 0);
        const Word expected = mask == 2 ? 1 : mask == 3 || mask == 1 ? Word(-1) : 0;
        require(Cpu(*result).r(3) == expected, "Missing records and descending scores");
        if (mask != 3) continue;
        auto tie = suite.compare(*s, owner::compareManagers,
                                 {.reply = rankings, .change = replace(season(0) + 196, season(1) + 196, 100)});
        require(!Cpu(*tie).r(3), "Equal scores");
        c.put32(season(1) + 196, 0x80000005);
        require(Cpu(*inspect(*s, owner::compareManagers, 0)).r(3) == 0x80000005u - 100, "Wrapped subtraction");
        c.set(4, missing);
        suite.compare(*s, owner::compareManagers, {.fault = true, .repeat_unobserved = true});
    }
    for (bool monthly : {true, false}) {
        const Word entry = monthly ? 0x103889e0 : 0x10388b80;
        const auto fn = monthly ? owner::monthlyManager : owner::annualManagers;
        auto empty = standings(entry, 0);
        require(!Cpu(*inspect(*empty, fn, 0)).r(3), "Empty league");
        auto s = standings(entry, 11);
        Cpu c(*s);
        c.put32(team(0) + 144, 0);
        c.put32(coach(1) + 36, 0);
        dates(c, coach(1) + 76, 40, 2002);
        dates(c, coach(2) + 76, 50, 2001);
        c.put8(coach(2) + 107, 5);
        dates(c, coach(3) + 76, 40, 2002);
        dates(c, coach(4) + 76, 5, 2003);
        dates(c, coach(5) + 76, 30, 2002);
        c.put16(season(6) + 148, 0);
        c.put32(season(6) + 216, 95);
        c.put32(season(7) + 216, Word(-1));
        dates(c, coach(7) + 76, 100, 2001);
        if (monthly) {
            auto winner = inspect(*s, fn, 9);
            require(Cpu(*winner).r(3) == coach(5), "Exactly two weeks qualify and the first equal score wins");
            auto later = suite.compare(*s, fn, {.reply = rankings, .change = replace(team(6) + 144, season(6) + 216, 96)});
            require(Cpu(*later).r(3) == coach(6), "One extra point wins with no season matches");
            for (Word i = 0; i < 11; ++i) c.put32(season(i) + 216, i % 2 ? 0 : Word(-1));
            require(!Cpu(*inspect(*s, fn, 0)).r(3), "The monthly leader must have a positive score");
            c.put8(league + 67, 1);
            auto invalid = inspect(*s, fn, 4);
            require(!Cpu(*invalid).u8(running) && !Cpu(*invalid).r(3), "Invalid league mode");
        } else {
            auto winners = inspect(*s, fn, 7);
            Cpu out(*winners);
            require(out.r(3) == 3 && out.u32(list) == team(7) && out.u32(list + 4) == team(8) &&
                        out.u32(list + 8) == team(9) && out.u32(list + 12) == team(3),
                    "Strict 28-week cutoff and three places compacted in order");
            auto extra = suite.compare(*s, fn, {.reply = rankings, .change = replace(team(6) + 144, season(6) + 148, 0x10000)});
            require(Cpu(*extra).u32(list) == team(6), "First qualifying match");
        }
        c.set(2, missing);
        suite.compare(*s, fn, {.fault = true, .repeat_unobserved = true});
    }
}

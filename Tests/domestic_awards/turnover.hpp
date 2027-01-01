// Zero-based final days of each month in the 2001 and 2002 fixtures.
constexpr Word monthEnds[] = {30, 58, 89, 119, 150, 180, 211, 242, 272, 303, 333, 364};

// The daily update uses the monthly ratings pointer as a gate before
// dispatching to the selector. Compare two copies of identical standings,
// attaching that table in only one of them.
void russianTurnover(const State& base) {
    using Ratings = DeterministicWorld<month_ratings::entries, month_ratings_diagnostics, RandomDraws::compare>;
    constexpr Word table = world_scratch + 0x4200, line = world_scratch + 0x4300;
    constexpr Word group = address(owner::russia.id);
    constexpr std::array<Word, 2> players{3406, 9795};
    auto s = clone(base);
    Cpu c(*s);
    const auto prizes = c.u32(group + 4), staff = c.u32(c.toc(-0x7be0));
    const auto index = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    const auto date = c.toc(-0x7b80);
    c.put16(date, 119); // April 30
    c.put16(date + 2, 2001);
    c.put8(date + 4, 0);
    c.put32(c.u32(c.u32(c.toc(-0x7bb4)) + 8) + 4 * owner::russia.id, group);
    require(!c.u32(group + 12), "No Russian history allocated");
    for (Word i = 0; i < 2; ++i) {
        const Word id = players[i], club = c.u32(staff + 112 * id + 36), award = c.u32(prizes + 12 + 12 * i);
        require(c.u32(c.u32(club + 48)) == 176 + i && c.u32(c.u32(award + 12)) == 176 + i,
                "Russian player and league");
        require(c.u8(award + 0x28) == 3 && c.u16(award + 0x2a) == 2001, "April in the prize calendar");
        c.put32(index + 8 * id, Word(-1));
        c.put32(index + 8 * id + 4, Word(-1));
        c.put32(line + 0x80 * i, id);
        c.put8(line + 0x80 * i + 0x35, 9 - i);
    }
    Ratings ratings(*s);
    ratings.invoke(0x10443850, {table, 0});
    ratings.invoke(0x10443f00, {table, 3, 2001});
    for (Word i = 0; i < 2; ++i)
        for (int game = 0; game < 3; ++game) ratings.invoke(0x10443f70, {table, line + 0x80 * i});
    ratings.compare("Two Russian player ratings");
    for (bool attach : {false, true}) {
        auto copy = clone(ratings.state());
        if (attach) Cpu(*copy).put32(group + 12, table);
        World world(*copy);
        AwardHistory history;
        if (attach) history.invoke(world, 0x106b4c40, {group, date});
        else world.invoke(0x106b4c40, {group, date});
        world.compare("Russian month boundary");
        Cpu out(world.state());
        require(out.u32(table + 4) == (attach ? 0u : 2u), "Ratings reset only when attached");
        for (Word i = 0; i < 2; ++i) {
            const Word prize = out.u32(prizes + 12 + 12 * i);
            require(out.u32(prize + 32) == (attach ? players[i] : Word(-1)), "Russian monthly winner");
            if (attach) require(history.word(60 * i + 16) == 341 + i * 3, "Russian prize in staff history");
        }
        std::cout << "Russia attached " << attach << ", staff history " << history.size() << '\n';
    }
}

// The Polish selector reads the managers' standings, yet the shared
// daily update still checks for a player ratings table first. Give each
// division a one-club table with an eligible manager from the recording.
void polishTurnover(const State& base, WorldRules rules = WorldRules::equivalence) {
    constexpr Word group = address(owner::poland.id), empty = world_scratch + 0x4200;
    auto s = clone(base);
    Cpu c(*s);
    const Word date = c.toc(-0x7b80), prizes = c.u32(group + 4);
    const Word leagues = c.u32(c.toc(-0x7b5c)), records = c.u32(c.toc(-0x7b48));
    const Word count = c.u32(c.toc(-0x7be4)), index = c.u32(records + 12);
    const bool play = rules == WorldRules::play;
    const Word table = c.u32(group + 12);
    require(bool(table) == play, "Polish monthly history");
    c.put16(date, 211); // July 31
    c.put16(date + 2, 2001);
    c.put8(date + 4, 0);
    c.put16(records + 20, 6);
    c.put16(records + 22, 2001);
    c.put8(empty + 12, 6);
    c.put16(empty + 14, 2001);
    c.put32(c.u32(c.u32(c.toc(-0x7bb4)) + 8) + 4 * owner::poland.id, group);
    std::array<Word, 2> managers{};
    for (Word i = 0; i < 2; ++i) {
        const Word division = c.u32(c.toc(i ? -0x69fc : -0x7b58));
        const Word season = world_scratch + 0x4500 + 0x200 * i;
        const Word source = c.u32(leagues + 4 * (7 + i)), club = c.u32(c.u32(source + 176));
        const Word coach = c.u32(club + 144), id = c.u32(coach), profile = c.u32(coach + 28);
        const Word award = c.u32(prizes + 4 * (4 + i * 5));
        require(profile && id < count && c.u32(coach + 36) == club, "Manager and club in recorded division");
        require(c.u32(c.u32(award + 12)) == division && c.u8(award + 0x28) == 6, "Polish July prize");
        const Word record = id < count - 16 ? c.u32(profile) : c.u32(c.toc(-0x79f4)) + id - (count - 16);
        const Word row = c.u32(records + 8) + record * 220;
        c.put32(row + 140, id);
        c.put32(row + 216, 500);
        c.put16(coach + 76, 0);
        c.put16(coach + 78, 2001);
        c.put32(index + id * 8, Word(-1));
        c.put32(index + id * 8 + 4, Word(-1));
        c.put32(leagues + division * 4, season);
        c.put8(season + 67, 2);
        c.put16(season + 62, 1);
        c.put32(season + 176, season + 0x100);
        c.put32(season + 0x100, club);
        managers[i] = id;
    }
    if (play) {
        // A new calendar created in February may initially start in
        // July of that same year. A stale February callback must never
        // erase a July result already stored for a later season.
        for (bool populated : {false, true}) {
            auto spring = clone(*s);
            Cpu cpu(*spring);
            cpu.put16(date, monthEnds[1]);
            cpu.put16(records + 20, 1);
            cpu.put8(table + 12, 1);
            if (populated) {
                for (Word i : {0, 1}) cpu.put32(cpu.u32(prizes + 4 * (4 + 5 * i)) + 32, managers[i]);
            }
            World trial(*spring, rules);
            AwardHistory files;
            if (populated) trial.invoke(0x106b44c0, {group, date});
            else files.invoke(trial, 0x106b44c0, {group, date});
            trial.compare("Spring start and stale month");
            Cpu after(trial.state());
            for (Word i : {0, 1}) {
                const Word july = after.u32(prizes + 4 * (4 + 5 * i)) + 32;
                require(after.u16(july + 10) == (populated ? 2001 : 2000) &&
                        after.u32(july) == (populated ? managers[i] : Word(-1)) &&
                        after.u32(july + 7 * 12) == (populated ? Word(-1) : managers[i]),
                        "Only an empty season may move back");
            }
            require(files.size() == (populated ? 0u : 120u), "Spring manager history");
        }
    }
    for (bool attach : {false, true}) {
        if (play && !attach) continue;
        if (!play) c.put32(group + 12, attach ? empty : 0);
        World world(*s, rules);
        AwardHistory history;
        if (attach) history.invoke(world, 0x106b44c0, {group, date});
        else world.invoke(0x106b44c0, {group, date});
        world.compare("Polish month boundary");
        Cpu out(world.state());
        require(out.u8((play ? table : empty) + 12) == (attach ? 7 : 6), "Polish calendar transition");
        for (Word i = 0; i < 2; ++i) {
            const Word prize = out.u32(prizes + 4 * (4 + 5 * i));
            require(out.u32(prize + 32) == (attach ? managers[i] : Word(-1)), "Polish monthly winner");
            if (attach) require(history.word(60 * i + 16) == 276 + i, "Polish prize in staff history");
        }
        std::cout << "Poland attached " << attach << ", staff history " << history.size() << '\n';
        if (play) {
            world.invoke(0x106b44c0, {group, date});
            // Keep the prior winners in the live calendars while closing
            // the next month. The two managers stay eligible throughout.
            world.compare("No repeated Polish prize for the same month");
            auto next = clone(world.state());
            for (Word step = 1; step <= 12; ++step) {
                const Word month = (6 + step) % 12, year = 2001 + (6 + step) / 12;
                Cpu cpu(*next);
                cpu.put16(date, monthEnds[month]);
                cpu.put16(date + 2, year);
                cpu.put16(records + 20, month);
                cpu.put16(records + 22, year);
                World transition(*next, rules);
                constexpr ExpectedCalls selector{0x106b46d0, 1};
                if (month == 5) {
                    transition.invoke_with(0x10444490, {group, date}, {}, [](State&, auto call) { return call(); }, selector);
                } else {
                    history.invoke(transition, 0x10444490, {group, date}, AwardHistory::Access::append, selector);
                }
                transition.compare("Polish season change");
                Cpu after(transition.state());
                require(after.u8(table + 12) == (month + 1) % 12 && history.size() == 120 * (step + (step < 11)),
                        "Polish manager prizes, June excluded");
                for (Word i : {0, 1}) {
                    const Word first = after.u32(prizes + 4 * (4 + 5 * i)) + 32;
                    require(after.u32(first) == managers[i] && after.u16(first + 10) == (step == 12 ? 2002 : 2001),
                            "July award retained through the season");
                    if (month != 5) require(after.u32(first + 12 * (step % 12)) == managers[i], "Manager of the month");
                    if (step == 12) require(after.u32(first + 12) == Word(-1), "Next August open");
                }
                next = clone(transition.state());
            }
        }
    }
}

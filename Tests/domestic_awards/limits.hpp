// Select among four real players with controlled monthly totals. The
// three older players all finish ahead of the junior. This satisfies
// the selector's separate rule about older players already considered.
struct MonthlyCase {
    Word nation, entry, slot;
    std::array<int, 5> managerLeagues;
    Word maximum;
};

void monthlyLimit(const State& base, const MonthlyCase& test, Word age, WorldRules rules) {
    auto s = clone(base);
    Cpu c(*s);
    const Word group = address(test.nation), awards = c.u32(group + 4);
    const Word prize = c.u32(awards + test.slot * 4), slot = prize + 0x20;
    const Word division = c.u32(prize + 12), key = c.u32(division);
    const Word table = c.u32(group + 12), rows = world_scratch + 0x1000;
    require(c.u8(prize + 0xb0) && c.u32(slot) == Word(-1), "Initial monthly prize");
    c.put32(table, rows);
    c.put32(table + 4, 4);
    c.put32(table + 8, 4);
    c.put8(table + 12, c.u8(slot + 8));
    c.put16(table + 14, c.u16(slot + 10));

    // No competing manager prizes. The lookup still visits all four
    // or five actual league keys and sees a valid empty competition.
    const auto empty = world_scratch + 0x1100;
    c.put8(empty + 67, 2);
    const auto leagues = c.u32(c.toc(-0x7b5c));
    for (int cell : test.managerLeagues) {
        if (cell) c.put32(leagues + 4 * c.u32(c.toc(cell)), empty);
    }

    const Word staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    const Word index = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    Word club = 0, junior = 0, selected = 0;
    for (Word id = 0; id < count && selected < 4; ++id) {
        const Word person = staff + id * 112;
        if (!c.u32(person + 20) || !c.u32(person + 36)) continue;
        if (!club) club = c.u32(person + 36);
        if (c.u32(person + 36) != club) continue;
        c.put32(index + id * 8, Word(-1));
        c.put32(index + id * 8 + 4, Word(-1));
        const Word row = rows + selected * 12;
        c.put32(row, id);
        c.put32(row + 4, key);
        c.put16(row + 8, (9 - selected) * 3);
        c.put8(row + 10, 3);
        c.put8(row + 11, selected == 3 ? age : 27);
        junior = id;
        ++selected;
    }
    require(selected == 4, "Four players at a captured club");
    c.put32(club + 48, division);
    c.put32(staff + (count - 1) * 112 + 36, club);
    c.put16(c.toc(-0x7bb0) + 0x2c58, 0);

    AwardHistory history;
    World w(*s, rules);
    const bool eligible = age <= test.maximum;
    if (test.nation == owner::germany.id && !eligible) w.invoke(test.entry, {group});
    else history.invoke(w, test.entry, {group});
    w.compare("Monthly age " + std::to_string(age));
    Cpu out(w.state());
    require(out.u32(slot) == (eligible ? junior : Word(-1)), "Age " + std::to_string(age) + " in " +
            hex_address(test.entry));
    const auto baseline = test.nation == owner::germany.id ? 0u : 60u;
    require(history.size() == baseline + (eligible ? 60 : 0), "Monthly history length");
    if (eligible) require(history.word(baseline + 16) == c.u32(c.u32(prize + 8)), "Monthly prize key");
    std::cout << "Monthly " << test.nation << " age " << age << " winner " << out.u32(slot)
              << " history " << history.size() << '\n';
}

void ages(const State& base, WorldRules rules = WorldRules::equivalence) {
    constexpr MonthlyCase cases[] = {
        {7, 0x1043e2d0, 5, {-0x67a0, -0x67a4, -0x67a8, -0x67ac, -0x6874}, 20},
        {10, 0x1043fda0, 11, {}, 20},
        {17, 0x10449280, 6, {-0x67c0, -0x67c4, -0x67c8, -0x67cc}, 21},
    };
    for (const auto& test : cases) {
        // The German senior prize has its own two-division play check.
        if (test.nation == owner::germany.id && rules == WorldRules::play) continue;
        for (Word age : {20, 21, 22}) monthlyLimit(base, test, age, rules);
    }
}

// In this week the two German awards are both player of the month.
// Keep actual staff, clubs, divisions and ages. Supply only three
// appearances with averages 9, 8, 7, and optionally 6 in each league.
void germanDivisions(const State& base, bool includeJunior, WorldRules rules = WorldRules::equivalence) {
    auto s = clone(base);
    Cpu c(*s);
    const Word group = address(owner::germany.id), awards = c.u32(group + 4);
    const Word table = c.u32(group + 12), rows = world_scratch + 0x1000;
    const Word count = includeJunior ? 4 : 3;
    const Word staff = c.u32(c.toc(-0x7be0)), indices = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    constexpr Word players[][4] = {{436, 1399, 1748, 2030}, {315, 610, 625, 2080}};
    Word slot[2]{};
    c.put32(table, rows);
    c.put32(table + 4, 2 * count);
    c.put32(table + 8, 2 * count);
    for (Word league = 0; league < 2; ++league) {
        const auto award = c.u32(awards + (7 + 4 * league) * 4);
        const auto division = c.u32(award + 12);
        slot[league] = award + 0x20;
        require(c.u32(c.u32(award + 8)) == 57 + league && c.u32(division) == 16 + league &&
                c.u32(slot[league]) == Word(-1), "German prize identity");
        for (Word rank = 0; rank < count; ++rank) {
            const auto id = players[league][rank], person = staff + id * 112, club = c.u32(person + 36);
            const auto age = c.u16(person + 0x5c);
            require(c.u32(person + 20) && c.u32(club + 48) == division && (age <= 20) == (rank == 3),
                    "Captured German player and division");
            c.put32(indices + id * 8, Word(-1));
            c.put32(indices + id * 8 + 4, Word(-1));
            const auto row = rows + (league * count + rank) * 12;
            c.put32(row, id);
            c.put32(row + 4, c.u32(division));
            c.put16(row + 8, 3 * (9 - rank));
            c.put8(row + 10, 3);
            c.put8(row + 11, age);
        }
    }
    c.put8(table + 12, c.u8(slot[0] + 8));
    c.put16(table + 14, c.u16(slot[0] + 10));
    c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
    World world(*s, rules);
    AwardHistory archive;
    archive.invoke(world, 0x1043fda0, {group});
    world.compare("Two monthly German selection rules");
    Cpu out(world.state());
    const bool play = rules == WorldRules::play;
    const bool two = play || includeJunior;
    require(out.u32(slot[0]) == 436 && out.u32(slot[1]) == (play ? 315u : includeJunior ? 2080u : Word(-1)),
            "German player of the month in each division");
    require(archive.size() == (two ? 120u : 60u) && archive.word(16) == 57 &&
            (!two || archive.word(76) == 58), "German prize history");
    std::cout << "German divisions " << out.u32(slot[0]) << " / " << out.u32(slot[1])
              << ", history " << archive.size() << '\n';
}

// Exercise the public callback with a small World Cup statistics table.
// Use real players and their national sides on a copy of the recorded week.
// Only the first four scored. Keep minutes fixed while varying starts.
struct Scorer { Word id, team; };
constexpr Scorer leaders[] = {{42090, 5779}, {17261, 5821}, {21196, 5825}, {12017, 5961}};

void goldenBoot(const State& initial, Word games, bool firstStarts, bool fourthStarts,
                std::array<Word, 3> expected, WorldRules rules) {
    auto s = clone(initial);
    Standings data(*s, 195); // July 15
    auto& c = data.c;
    const Word id = c.u32(c.toc(-0x7bc0)), competition = c.u32(c.toc(-0x7bbc)) + id * 108;
    c.put32(data.groups, address(0));
    constexpr Word stage = world_scratch + 0x3000, stats = stage + 0x500;
    constexpr Word players = stats + 0x700, sides = players + 0x800;
    c.put32(c.u32(c.toc(-0x7b5c)) + id * 4, stage);
    c.put32(stage + 4, competition);
    c.put32(stage + 8, stats);
    c.put8(stage + 70, 7);
    c.put32(stats + 0x5b0, stage);
    constexpr Word ids[] = {
        42090, 17261, 21196, 12017, 21406, 17702, 21221, 13153, 16684, 10473, 22346,
        17719, 10482, 12246, 3838, 3283, 3746, 44107, 43186, 42448, 0, 3, 6,
    };
    const Word base = c.u32(c.toc(-0x7b50)) - 2 * c.u32(c.toc(-0x7b04));
    std::set<Word> teams;
    for (Word i = 0; i < std::size(ids); ++i) {
        const Word player = ids[i], person = data.staff + player * 112;
        const Word team = c.u32(c.u32(person + 12) + 104) + base;
        if (i < std::size(leaders))
            require(player == leaders[i].id && team == leaders[i].team, "Scorer and national side");
        c.put32(person + 32, c.u32(c.toc(-0x7be8)) + 584 * team);
        teams.insert(team);
        const Word row = players + 48 * (std::size(ids) - i - 1);
        const Word starts = i == 0 ? Word(firstStarts) : (i == 3 && !fourthStarts ? 0 : games);
        c.put32(row, player);
        c.put32(row + 4, player);
        c.put32(row + 8, team);
        c.put8(row + 12, games);
        c.put8(row + 13, games - starts);
        c.put8(row + 14, i < std::size(leaders) ? games + 1 - i : 0);
        c.put16(row + 26, games * 10 - 1 - i / 2);
        c.put32(row + 44, games * (i == 0 || i == 3 ? 45 : 90));
    }
    Word item = sides;
    for (Word team : teams) {
        c.put32(item, team);
        c.put8(item + 4, games);
        item += 124;
    }
    c.put32(stats + 12, sides);
    c.put32(stats + 20, teams.size());
    c.put8(stats + 24, 255);
    c.put32(stats + 28, players);
    c.put32(stats + 36, std::size(ids));
    c.put8(stats + 40, 255);

    AwardHistory files;
    World w(*s, rules, publicationBudget);
    files.invoke(w, 0x1044c9e0, {address(0), data.date});
    w.compare("World Cup");
    require(files.size(AwardHistory::annual) == 80 && files.size(AwardHistory::teams) == 584 &&
            files.size() == (3 + 11) * 60, "Golden Boot podium and team of the tournament");
    for (Word i = 0; i < expected.size(); ++i) {
        const auto [player, team] = leaders[expected[i]];
        require(files.word(i * 24 + 16, AwardHistory::annual) == player &&
                files.word(i * 24 + 20, AwardHistory::annual) == games + 1 - expected[i] &&
                files.word(i * 24 + 24, AwardHistory::annual) == team &&
                files.word(i * 60 + 16) == 159 && files.word(i * 60 + 28) == i + 1,
                "Golden Boot scorer, goals, side and place " + std::to_string(i + 1));
    }
    for (Word i = 0; i < 11; ++i)
        require(files.word((3 + i) * 60 + 16) == 160 && files.word(i * 28, AwardHistory::teams) != Word(-1),
                "World Cup starting eleven");
}

void cup(const State& initial, WorldRules rules) {
    const bool play = rules == WorldRules::play;
    constexpr std::array<Word, 3> leadersByGoals{0, 1, 2}, starters{1, 2, 3}, lateBronze{1, 2, 0};
    for (Word games : {3, 7}) {
        goldenBoot(initial, games, false, true, play ? leadersByGoals : starters, rules);
        goldenBoot(initial, games, true, true, leadersByGoals, rules);
        // A lower threshold fills a vacant place without re-ranking.
        goldenBoot(initial, games, false, false, play ? leadersByGoals : lateBronze, rules);
    }
}

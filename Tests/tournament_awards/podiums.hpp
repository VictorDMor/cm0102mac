// Use the recorded annual standings, before changing any club assignment.
// Clear only the file links for the empty temporary histories. Recruitment
// following a reputation change can close out existing injuries here.
struct Standings {
    Cpu c;
    Word staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    Word manager = c.u32(c.toc(-0x7bb4)), groups = c.u32(manager + 8), date = c.toc(-0x7b80);
    Word index = c.u32(c.u32(c.toc(-0x7b48)) + 12);

    explicit Standings(State& state, Word day) : c(state) {
        const auto injuries = c.u32(c.toc(-0x7ba0)), rows = c.u32(injuries);
        require(c.u32(c.u32(manager + 16) + 4) == 13911 && c.u32(c.u32(injuries + 12) + 4) == 52,
                "Captured ratings and injury history");
        c.put16(date, day);
        c.put16(date + 2, 2002);
        c.put8(date + 4, 0);
        for (Word i = 0; i < count; ++i) {
            for (Word offset : {0, 4}) {
                c.put32(index + i * 8 + offset, Word(-1));
                c.put32(rows + i * 36 + 24 + offset, Word(-1));
            }
        }
    }

    Word clubField(Word staffId) const {
        require(staffId < count, "Recorded player");
        return staff + staffId * 112 + 36;
    }
    void changeClub(Word staffId) {
        if (!staffId) return;
        // Change only the club pointer to Sao Paulo on this copy.
        // Both players retain their nationalities and recorded scores.
        const Word origin = c.u32(clubField(staffId)), destination = c.u32(clubField(42448));
        require(c.u32(origin) == (staffId == 42090 ? 1800 : 4398) && c.u32(destination) == 4712, "Club assignment");
        c.put32(clubField(staffId), destination);
    }
};

struct Podium {
    Word title;
    std::array<Word, 3> players;
};

void verifyPodiums(const Standings& before, State& after, AwardHistory& files, std::span<const Podium> podiums) {
    Cpu c(after);
    require(files.size() == 180 * podiums.size() && files.size(AwardHistory::annual) == 80 * podiums.size(),
            "Complete annual and staff histories");
    std::set<Word> seen;
    for (Word i = 0; i < podiums.size(); ++i) {
        const auto& podium = podiums[i];
        for (Word j = 0; j < 3; ++j) {
            const Word id = podium.players[j], row = 180 * i + j * 60;
            require(seen.insert(id).second && files.word(i * 80 + 16 + j * 24, AwardHistory::annual) == id,
                    "Unique annual podium " + std::to_string(podium.title));
            require(files.word(row + 16) == podium.title && files.word(row + 20) == 2002 &&
                    files.word(row + 28) == j + 1 && c.u32(before.index + 8 * id) == row &&
                    c.u32(before.index + 8 * id + 4) == row, "Staff entry for each place");
            require(files.word(row + 8) == c.u32(c.u32(before.clubField(id))), "Club at publication");
        }
    }
}

// Sorting and publishing four prizes against the full table takes
// up to 99 million instructions with PC profiling enabled.
constexpr std::uint64_t publicationBudget = 120'000'000;

void continental(const State& initial, bool legacy, Word move) {
    auto s = clone(initial);
    Standings data(*s, 166); // June 16
    data.changeClub(move);
    const Podium results[] = {
        {4, {3838, 3283, 3746}}, {2, {17261, 17702, 17719}},
        {3, {44107, 43186, move == 42090 ? 42090u : 42448u}},
    };
    AwardHistory files;
    if (legacy) {
        data.c.put32(data.groups + 4, address(1));
        World world(*s, publicationBudget);
        files.invoke(world, 0x106b3070, {address(1), data.date});
        world.compare("Legacy continental awards");
        verifyPodiums(data, world.state(), files, results);
    } else {
        // The current group has a fourth continent but only three
        // complete podiums on these standings. Check its annual writes
        // independently through the registered award owner.
        const auto group = data.c.u32(data.groups + 4);
        require(data.c.u16(group + 8) == 6 && data.c.u32(data.c.u32(data.c.u32(group) + 12)) == 0x104409c0,
                "Current international variant");
        using Annual = DeterministicWorld<year_award::entries, year_award_diagnostics, RandomDraws::compare>;
        Annual world(*s, publicationBudget);
        files.invoke(world, 0x104409c0, {group, data.date}, AwardHistory::Access::append, {0x1044cf90, 3});
        world.compare("Current continental awards");
        verifyPodiums(data, world.state(), files, results);
    }
    std::cout << "Continents legacy " << legacy << " changed club " << move << " third " << results[2].players[2] << '\n';
}

void standings(const State& initial) {
    for (bool legacy : {true, false})
        for (Word move : {0, 42090, 17261}) continental(initial, legacy, move);

    for (const auto& [move, dual] : {std::pair{0u, false}, {17261u, false}, {0u, true}}) {
        auto s = clone(initial);
        Standings data(*s, 166);
        data.changeClub(move);
        if (dual) {
            // The top forward also qualifies for midfield. A podium in
            // the earlier category excludes him from the later one.
            const auto profile = data.c.u32(data.staff + 112 * 17261 + 20);
            require(data.c.u8(profile + 0x13) == 8 && data.c.u8(profile + 0x15) == 20, "Recorded positions");
            data.c.put8(profile + 0x13, 20);
        }
        data.c.put32(data.groups + 8, address(2));
        World world(*s, publicationBudget);
        AwardHistory files;
        files.invoke(world, 0x105e5080, {address(2), data.date});
        world.compare("European position awards");
        Podium results[] = {
            {225, {17702, 21221, 13153}}, {226, {16684, 10473, 22346}},
            {227, {17719, 10482, 12246}}, {228, {17261, 21196, 12017}},
        };
        if (dual) {
            results[2].players = {17261, 17719, 10482};
            results[3].players = {21196, 12017, 21406};
        }
        verifyPodiums(data, world.state(), files, results);
    }

    auto s = clone(initial);
    Standings data(*s, 156); // June 6
    data.c.put32(data.groups + 4, address(1));
    World world(*s);
    AwardHistory files;
    files.invoke(world, 0x106b3070, {address(1), data.date});
    world.compare("Legacy international publication");
    constexpr Podium worldwide[] = {{1, {44107, 43186, 42090}}};
    verifyPodiums(data, world.state(), files, worldwide);
}

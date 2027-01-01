// League manager of the year, from the competition's club list through
// the manager ranking and the actual annual and individual histories.
// The four contenders are the human manager at Arsenal and three AIs.
// Keep everyone else behind on points and too recent to qualify.
struct Season {
    static constexpr std::array<Word, 4> clubs{550, 582, 992, 1034};
    Word group, prize, date, indices, board;
    std::array<Word, 4> managers{};

    Season(guest::Cpu& c, Word rank, Word start, Word confidence) {
        const auto groups = c.u32(c.u32(c.toc(-0x7bb4)) + 8);
        group = c.u32(groups + 7 * 4);
        prize = c.u32(c.u32(group + 4) + 6 * 4);
        require(c.u32(c.u32(prize + 8)) == 104 && !c.u8(prize + 28) && c.u16(prize + 24) == 7500 &&
                    c.u16(prize + 26) == 3500, "English manager of the year");
        const auto staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
        const auto teams = c.u32(c.toc(-0x7be8)), number = c.u32(c.toc(-0x7b50));
        const auto human = staff + (count - 1) * 112, arsenal = c.u32(human + 36), division = c.u32(arsenal + 48);
        require(arsenal == teams + 584 * clubs[0] && c.u32(arsenal + 144) == human && c.u32(division) == 7,
                "Arsenal and the human manager");
        const auto history = c.u32(c.toc(-0x7b48)), records = c.u32(history + 8);
        board = c.u32(c.u32(c.toc(-0x79f0)));
        indices = c.u32(history + 12);
        date = c.toc(-0x7b80);
        c.put16(date, 149); // May 30
        c.put16(date + 2, 2002);
        c.put8(date + 4, 0);
        c.put32(prize + 40, Word(-1));
        c.put32(prize + 44, Word(-1));
        const std::array<Word, 4> scores{1000 - 200 * rank, 900, 700, 500};
        for (Word i = 0; i < number; ++i) {
            const auto team = teams + 584 * i;
            if (c.u32(team + 48) != division) continue;
            const auto manager = c.u32(team + 144);
            if (!manager) continue;
            const auto key = c.u32(manager), profile = c.u32(manager + 28);
            require(key < count && profile && c.u32(team) == i, "League manager and club keys");
            const auto record = key < count - 16 ? c.u32(profile) : c.u32(c.toc(-0x79f4)) + key - (count - 16);
            const auto row = records + 220 * record;
            c.put32(row + 140, key);
            c.put16(row + 148, 38);
            c.put32(row + 204, c.u32(c.u32(team + 44) + 104));
            c.put32(indices + 8 * key, Word(-1));
            c.put32(indices + 8 * key + 4, Word(-1));
            const auto found = std::find(clubs.begin(), clubs.end(), i);
            if (found == clubs.end()) {
                c.put32(row + 196, 50);
                c.put16(manager + 76, 147);
                c.put16(manager + 78, 2002);
                continue;
            }
            const auto j = found - clubs.begin();
            managers[j] = manager;
            c.put32(row + 196, scores[j]);
            c.put16(manager + 76, j ? 1 : start);
            c.put16(manager + 78, 2001);
            c.put16(board + 76 * i + 6, confidence);
            for (Word field : {40, 42, 44}) c.put16(profile + field, 1000);
        }
        require(managers[0] == human && managers[1] && managers[2] && managers[3], "Four contenders");
    }

    void verify(guest::Cpu& c, const AwardHistory& files, Word rank, bool eligible, Word before) const {
        std::array<Word, 4> order{1, 2, 3, 0};
        if (eligible) std::rotate(order.begin() + rank, order.end() - 1, order.end());
        require(files.size() == 180 && files.size(AwardHistory::annual) == 80, "Annual and individual record sizes");
        constexpr Word local[]{7500, 5625, 3750}, global[]{3500, 2625, 1750};
        for (Word i = 0; i < 4; ++i) {
            const auto j = order[i], club = clubs[j], manager = managers[j], key = c.u32(manager);
            const auto profile = c.u32(manager + 28), team = c.u32(manager + 36);
            require(c.u32(team) == club, "Employer");
            const auto value = c.u16(board + 76 * club + 6);
            if (i == 3) {
                require(value == before && c.u16(profile + 40) == 1000 && c.u16(profile + 42) == 1000 &&
                            c.u16(profile + 44) == 1000 && c.u32(indices + key * 8) == Word(-1), "No fourth-place bonus");
                continue;
            }
            const auto at = 60 * i;
            require(files.word(16 + 24 * i, AwardHistory::annual) == key &&
                        files.word(24 + 24 * i, AwardHistory::annual) == club &&
                        files.word(at + 8) == club && files.word(at + 16) == 104 && files.word(at + 28) == i + 1 &&
                        c.u32(indices + key * 8) == at, "Podium and individual record agree");
            const bool domestic = c.u32(team + 44) == c.u32(manager + 12);
            const auto home = domestic ? local[i] : local[i] / 2 + global[i] / 2;
            require(c.u16(profile + 40) == home && c.u16(profile + 42) == local[i] &&
                        c.u16(profile + 44) == global[i], "Reputation by rank and nationality");
            require(value == std::clamp(before + 1000, 6500u, 10000u), "Same board rule for all three");
        }
    }
};

// Watch the first read of the manager's appointment in a separate
// board review. Passing this check alone does not imply dismissal.
struct Tenure : MemoryObserver {
    Word target = 0;
    bool seen = false;
    void mapped(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word address, const std::uint8_t*, unsigned) override {
        if (address == target) seen = true;
    }
};

bool checksTenure(const State& result, Word manager, Word score) {
    Tenure watch;
    auto trial = clone(result);
    guest::Cpu c(*trial);
    const auto object = c.u32(c.toc(-0x79f0)), club = c.u32(manager + 36);
    const auto row = c.u32(object) + c.u32(club) * 76;
    require(!(c.u8(row + 2) & 0x40), "No departure already posted");
    c.put16(row + 6, score);
    watch.target = manager + 76;
    trial->memory.date_observer = &watch;
    const auto top = c.sp();
    c.set({{3, object}, {4, club}, {5, 0}});
    c.set_lr(return_sentinel);
    trial->pc = 0x101a8ad0;
    trial->budget = trial->executed + 1000000;
    run_until(*trial, return_sentinel);
    trial->memory.date_observer = nullptr;
    require(trial->pc == return_sentinel && c.sp() == top, "Board review returned");
    return watch.seen;
}

void election(const State& snapshot, Word rank, Word start, Word confidence = 1800) {
    auto initial = clone(snapshot);
    guest::Cpu cpu(*initial);
    cpu.set(2, toc);
    Season season(cpu, rank, start, confidence);
    AwardHistory files;
    World world(*initial);
    files.invoke(world, 0x10444c40, {season.group, season.date, season.prize, 7},
                 AwardHistory::Access::append, {0x10435c50, 3});
    world.compare("Manager of the year");
    guest::Cpu c(world.state());
    // The date shifted back by 28 weeks is November 15 (day 318).
    // The appointment must be strictly earlier, even with the top score.
    season.verify(c, files, rank, start < 318, confidence);
    if (!rank && confidence == 1800) {
        const auto manager = season.managers[0], score = Word(c.u16(season.board + 76 * Season::clubs[0] + 6));
        require(checksTenure(world.state(), manager, score) == (start == 318), "Award crosses the review threshold");
        if (start == 317) {
            require(checksTenure(world.state(), manager, 4275) && !checksTenure(world.state(), manager, 4276),
                    "Review checks tenure through 4275 inclusive");
        }
    }
    world.check_corruption(season.board + 76 * Season::clubs[0] + 6);
    std::cout << "English manager standings, rank=" << rank + 1 << " day=" << start << " board=" << confidence << '\n';
}

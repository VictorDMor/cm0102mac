void roles(guest::Cpu& c, Word profile, Word i, bool direct) {
    for (Word field = 15; field <= 25; ++field) c.put8(profile + field, 1);
    if (i < 6) {
        // A is central and wide. B plays both wings. All four
        // remaining midfielders play exclusively in the centre.
        c.put8(profile + 19, 20);
        if (i != 1) c.put8(profile + 25, 20);
        if (i == 1 || (i == 0 && !direct)) c.put8(profile + 23, 20);
        if (i == 1 || (i == 0 && direct)) c.put8(profile + 24, 20);
    } else if (i == 6 || i == 13) c.put8(profile + 15, 20);
    else {
        const bool striker = i == 11 || i == 12 || i == 14 || i == 16;
        c.put8(profile + (striker ? 21 : 17), 20);
        c.put8(profile + (i == 7 ? 23 : i == 8 ? 24 : 25), 20);
    }
}

// With two central midfield spots and two wings, a central specialist
// can fit by moving A to one wing and B across to the other. The
// original tests single moves only. Compare a single-move control and
// a different nomination order with exactly the same four profiles.
void rotations(World& world, const Selection& data) {
    guest::Cpu c(world.state());
    const auto place = [](Word index) { return award + 84 + index * 28; };
    const auto assertMidfield = [&](std::array<Word, 4> expected, Word count) {
        require(c.u8(award + 660) == count && c.u32(place(5)) == expected[0] &&
                    c.u32(place(6)) == expected[1] && c.u32(place(7)) == expected[2] && c.u32(place(10)) == expected[3],
                "Midfield after nominations");
    };
    const auto nominate = [&](Word i, double grade, Word club) {
        world.invoke_with(0x1044aca0, {award, data.person(i), club, 0, 0}, {}, [&](State& s, auto call) {
            guest::Cpu(s).set_f(1, grade);
            return call();
        });
    };
    const auto& p = data.players;
    for (Word scenario : {0, 1, 2}) {
        world.invoke_with(0x1044b160, {award}, {}, [&](State& s, auto call) {
            guest::Cpu cpu(s);
            for (Word i = 0; i < 4; ++i)
                roles(cpu, cpu.u32(data.person(i) + 20), i, scenario == 1);
            return call();
        });
        const auto order = scenario == 2 ? std::array{2u, 3u, 0u, 1u} : std::array{0u, 1u, 2u, 3u};
        for (Word i : order) nominate(i, 9.75 - 0.25 * i, c.u32(data.person(i) + 36));
        if (scenario == 0) {
            assertMidfield({p[0], p[1], p[2], Word(-1)}, 3);
            const auto before = world.state().memory.copy_out(place(5), 24);
            const auto other = c.u32(data.person(1) + 36);
            nominate(0, 10.0, other);
            nominate(0, 8.0, other);
            require(c.f32(place(5) + 24) == 10.0 && world.state().memory.copy_out(place(5), 24) == before,
                    "A second club can improve the grade only");
        } else if (scenario == 1) {
            assertMidfield({p[3], p[1], p[2], p[0]}, 4);
            require(c.f32(place(10) + 24) == 9.75 && c.u32(place(10) + 16) == data.clubId,
                    "One move retains the first selection's grade and club");
        } else assertMidfield({p[2], p[0], p[3], p[1]}, 4);
        world.compare("Single relocation and two-move limit");
    }
}

// Take the same constraint through the league selector, including the
// statistics table, sorting, successive eligibility passes and storage.
// Each candidate started 36 of 38 matches. The table is in reverse
// order and the averages fall from 9.75 to 5.5 in quarter-point steps.
void league(World& world, const Selection& data) {
    constexpr Word stats = award + 0x2400, rows = stats + 0x660, clubs = rows + 0x400;
    constexpr Word annual = award + 0xa00;
    guest::Cpu c(world.state());
    const auto division = c.u32(data.club + 48), index = c.u32(division);
    const auto competition = c.u32(c.u32(c.toc(-0x7b5c)) + index * 4);
    require(competition && c.u8(competition + 67) != 1 && c.u8(competition + 70) == 7 &&
                c.i16(competition + 164) == 38, "Active league with seven reserves");
    for (bool direct : {false, true}) {
        constexpr auto p = annualEnglish;
        world.invoke_with(0x1044a5d0, {annual, p.group, p.slot, p.id, p.local, p.global, index, 1}, {0, 0, 1},
                          [&](State& s, auto call) {
            guest::Cpu cpu(s);
            cpu.put32(competition + 8, stats);
            std::set<Word> teams;
            for (Word i = 0; i < data.players.size(); ++i) {
                const auto player = data.person(i), profile = cpu.u32(player + 20);
                const auto id = data.players[i], club = cpu.u32(cpu.u32(player + 36));
                teams.insert(club);
                const auto row = rows + (17 - i) * 48;
                cpu.put32(row, id);
                cpu.put32(row + 4, id);
                cpu.put32(row + 8, club);
                cpu.put8(row + 12, 36);
                cpu.put16(row + 26, 351 - 9 * i);
                cpu.put32(data.indices + id * 8, Word(-1));
                cpu.put32(data.indices + id * 8 + 4, Word(-1));
                roles(cpu, profile, i, direct);
            }
            Word clubRow = clubs;
            for (Word id : teams) {
                cpu.put32(clubRow, id);
                cpu.put8(clubRow + 4, 38);
                clubRow += 124;
            }
            cpu.put32(stats + 12, clubs);
            cpu.put32(stats + 20, teams.size());
            cpu.put8(stats + 24, 0xff);
            cpu.put32(stats + 28, rows);
            cpu.put32(stats + 36, data.players.size());
            cpu.put8(stats + 40, 0xff);
            return call();
        });
        AwardHistory disk;
        disk.invoke(world, 0x10446040, {0, index, annual}, AwardHistory::Access::append, {0x1044b4b0, 1});
        // Both midfield reserve slots fill before the last specialist
        // arrives. He needs A and B to move, or just A in the control.
        const std::array<Word, 18> order{6, 7, 8, 9, 10, direct ? 5u : 0u, 1, 2, 11, 12, direct ? 0u : Word(-1),
                                         13, 14, 15, 3, 16, 17, 4};
        const Word total = direct ? 18 : 17;
        require(disk.size(AwardHistory::teams) == 584 && disk.size() == (total - 7) * 60 &&
                    (disk.word(576, AwardHistory::teams) >> 24) == total, "Team size and number of staff records");
        for (Word slot = 0; slot < order.size(); ++slot) {
            const auto player = order[slot], id = disk.word(slot * 28, AwardHistory::teams);
            if (player == Word(-1)) {
                require(id == Word(-1) && c.u32(data.indices + 8 * data.players[5]) == Word(-1),
                        "Unfilled wing and omitted specialist");
                continue;
            }
            const auto grade = std::bit_cast<float>(disk.word(slot * 28 + 24, AwardHistory::teams));
            require(id == data.players[player] && grade == 9.75 - 0.25 * player, "League selection and exact average");
            require(c.u32(data.indices + 8 * id) == (slot < 11 ? slot * 60 : Word(-1)), "League staff history");
        }
        world.compare("League table through team and staff files");
        world.invoke(0x1044a6d0, {annual, 0});
    }
}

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
void rotations(World& world, const Selection& data, bool play) {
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
    for (Word scenario : {0, 1, 2, 3}) {
        world.invoke_with(0x1044b160, {award}, {}, [&](State& s, auto call) {
            guest::Cpu cpu(s);
            for (Word i = 0; i < 4; ++i)
                roles(cpu, cpu.u32(data.person(i) + 20), i, scenario == 1);
            // With neither winger able to switch sides, no chain can fit.
            if (scenario == 3) cpu.put8(cpu.u32(data.person(1) + 20) + 24, 1);
            return call();
        });
        const auto order = scenario == 2 ? std::array{2u, 3u, 0u, 1u} : std::array{0u, 1u, 2u, 3u};
        for (Word i : order) nominate(i, 9.75 - 0.25 * i, c.u32(data.person(i) + 36));
        if (scenario == 0) {
            if (play) {
                assertMidfield({p[3], p[0], p[2], p[1]}, 4);
                for (Word i : {0, 1}) {
                    const auto row = place(i ? 10 : 6);
                    require(c.f32(row + 24) == 9.75 - 0.25 * i &&
                            c.u32(row + 16) == c.u32(c.u32(data.person(i) + 36)), "Moved grade and club");
                }
            } else assertMidfield({p[0], p[1], p[2], Word(-1)}, 3);
            const auto first = place(play ? 6 : 5);
            const auto before = world.state().memory.copy_out(first, 24);
            const auto other = c.u32(data.person(1) + 36);
            nominate(0, 10.0, other);
            nominate(0, 8.0, other);
            require(c.f32(first + 24) == 10.0 && world.state().memory.copy_out(first, 24) == before,
                    "A second club can improve the grade only");
        } else if (scenario == 1) {
            assertMidfield({p[3], p[1], p[2], p[0]}, 4);
            require(c.f32(place(10) + 24) == 9.75 && c.u32(place(10) + 16) == data.clubId,
                    "One move retains the first selection's grade and club");
        } else if (scenario == 2) assertMidfield({p[2], p[0], p[3], p[1]}, 4);
        else assertMidfield({p[0], p[1], p[2], Word(-1)}, 3);
        world.compare("Single relocation, two moves and an unreachable wing");
    }
}

// Every nonempty combination of left, right and centre for each of
// four midfielders. Independently try all 24 assignments to find the
// largest possible midfield, even when no legal four exists.
void allMidfields(const State& base, const Selection& data, bool original) {
    constexpr Word slots[]{5, 6, 7, 10}, required[]{4, 1, 4, 2};
    constexpr Word cases = 7 * 7 * 7 * 7;
    auto s = clone(base);
    guest::Cpu c(*s);
    auto& routes = team_award_diagnostics(*s);
    routes.original = original;
    s->budget = s->executed + 100'000'000;
    const auto call = [&](Word pc) {
        c.set(3, award);
        c.set_lr(return_sentinel);
        s->pc = pc;
        run_until(*s, return_sentinel);
        require(s->pc == return_sentinel, "Midfield call returned");
    };
    Word full = 0, shortfalls = 0;
    for (Word test = 0; test < cases; ++test) {
        call(0x1044b160);
        Word allowed[4], value = test;
        for (Word i = 0; i < 4; ++i) {
            const Word player = data.person(i), profile = c.u32(player + 20);
            allowed[i] = 1 + value % 7;
            value /= 7;
            roles(c, profile, i, false);
            for (Word bit : {0, 1, 2}) c.put8(profile + 23 + bit, allowed[i] & (1u << bit) ? 20 : 1);
            c.set({{4, player}, {5, c.u32(player + 36)}, {6, 0}, {7, 0}});
            c.set_f(1, 9.75 - 0.25 * i);
            call(0x1044aca0);
        }
        std::array<Word, 4> order{0, 1, 2, 3};
        unsigned best = 0;
        do {
            unsigned count = 0;
            for (Word i = 0; i < 4; ++i) count += (allowed[order[i]] & required[i]) != 0;
            best = std::max(best, count);
        } while (std::next_permutation(order.begin(), order.end()));
        Word seen = 0;
        for (Word i = 0; i < 4; ++i) {
            const auto row = award + 84 + 28 * slots[i], key = c.u32(row);
            if (key == Word(-1)) continue;
            const auto player = std::ranges::find(data.players, key) - data.players.begin();
            require(player < 4 && (allowed[player] & required[i]) && !(seen & (1u << player)) &&
                    c.f32(row + 24) == 9.75 - 0.25 * player, "Valid and unique midfielder");
            seen |= 1u << player;
        }
        const unsigned chosen = std::popcount(seen);
        require(chosen <= best && c.u8(award + 660) == chosen, "Midfield count");
        shortfalls += chosen < best;
        full += chosen == 4;
    }
    const auto& calls = original ? routes.original_calls : routes.returns;
    require(calls[team_award::Index::find(0x1044aca0)] == 4 * cases, "Midfield nomination route");
    require(shortfalls == (original ? 42u : 0u) && full == (original ? 1551u : 1593u), "Maximum legal midfield");
    std::cout << (original ? "Original " : "Play ") << full << " complete midfields, " << shortfalls
              << " shortfalls in " << cases << " combinations\n";
}

// Take the same constraint through the league selector, including the
// statistics table, sorting, successive eligibility passes and storage.
// Each candidate started 36 of 38 matches. The table is in reverse
// order and the averages fall from 9.75 to 5.5 in quarter-point steps.
void league(World& world, const Selection& data, bool play) {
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
        std::array<Word, 18> order{6, 7, 8, 9, 10, 5, 1, 2, 11, 12, 0, 13, 14, 15, 3, 16, 17, 4};
        if (!direct && play) std::swap(order[6], order[10]);
        if (!direct && !play) {
            order[5] = 0;
            order[10] = Word(-1);
        }
        const Word total = direct || play ? 18 : 17;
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

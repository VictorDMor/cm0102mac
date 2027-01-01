constexpr Word people = fixture + 0x2000, person = people + 3 * 112, clubs = fixture + 0x4000,
               club = clubs + 4 * 584, division = fixture + 0x6000, prize = fixture + 0x6100,
               cells = fixture + 0x6200, table = fixture + 0x6300, winner = table + 0x20,
               news = fixture + 0x6400, records = fixture + 0x6500, market = fixture + 0x6600,
               skills = fixture + 0x6700, samples = fixture + 0x6800, names = fixture + 0x6900;

auto contest(Word entry) {
    auto s = input(entry);
    Cpu c(*s);
    auto cell = [&](int offset, Word index, Word value) {
        c.put32(toc + offset, cells + index * 4);
        c.put32(cells + index * 4, value);
    };
    cell(-0x7be0, 0, people);
    cell(-0x7be8, 1, clubs);
    cell(-0x7b48, 2, records);
    cell(-0x7bf0, 3, news);
    cell(-0x7b90, 4, 8);
    cell(-0x7b88, 5, samples + 2);
    cell(-0x7b84, 6, samples);
    cell(-0x7b40, 7, market);
    c.put32(toc - 0x7b8c, samples);
    c.put16(samples, 5);
    c.put16(samples + 2, 9);
    c.put32(person + 0x14, skills);
    c.put32(person + 0x24, club);
    for (Word i = 0; i < 3; ++i) {
        c.put32(person + 0x28 + i * 4, names + i * 64);
        c.put32(names + i * 64 + 0x20, 100 + i);
    }
    c.put32(award + 8, prize);
    c.put32(award + 12, division);
    c.put32(award + 16, 71);
    c.put32(award + 20, 72);
    c.put16(award + 24, -40);
    c.put16(award + 26, 80);
    c.put8(award + 28, 251);
    c.put32(prize + 8, 43);
    c.put32(division, 11);
    c.put32(club, 4);
    c.put32(club + 0x30, division);
    c.put32(winner, 3);
    c.put8(table + 12, 10);
    c.put16(table + 14, 2001);
    return s;
}

void choice() {
    for (bool national : {false, true}) for (bool unattached : {false, true}) for (bool found : {false, true}) {
        auto s = contest(0x10442d60);
        Cpu c(*s);
        c.set({{4, table}, {5, 21}});
        if (national) c.put32(award + 12, 0);
        if (unattached) c.put32(person + 0x24, 0);
        const Reply service = [=](State& state, Word target, unsigned i) -> Word {
            Cpu a(state);
            if (i == 1) {
                require(target == 0x10444180 && a.r(3) == table && a.r(4) == (national ? Word(-1) : 11) &&
                            a.r(5) == 21, "Division and age criteria");
                return found ? winner : 0;
            }
            require(i == 2 && target == 0x10442e10 && a.r(3) == award && a.r(4) == 3 &&
                        a.r(5) == (unattached ? Word(-1) : 4) && a.r(6) == 10 && a.r(7) == 2001,
                    "Use the current club and table date");
            return 13;
        };
        auto after = suite.compare(*s, owner::selectWinner, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == (found ? 13u : 0u), "No award without a winner");
        if (found && !national)
            for (unsigned i : {1u, 2u}) suite.compare(*s, owner::selectWinner, {.reply = service, .stop_at = i});
    }
}

void registration() {
    for (Word month : {0u, 11u, 12u, 0x1ffu}) for (Word year : {2000u, 0x10007d1u})
        for (Word key : {0u, 3u, Word(-1)}) for (Word team : {4u, Word(-1), Word(-2)}) {
            auto s = contest(0x10442e10);
            Cpu c(*s);
            c.set({{4, key}, {5, team}, {6, month}, {7, year}});
            c.put8(award + 0xb0, 1);
            if (month == 0x1ffu) c.put8(award + 0x28, 255);
            const bool matched = month != 12 && year != 2000;
            const Word slot = month == 11 ? 11 : 0, row = award + 0x20 + slot * 12;
            const Reply service = [=](State& state, Word target, unsigned i) -> Word {
                Cpu a(state);
                require(matched, "No calls without an exact date");
                if (target == 0x10435c50) {
                    require(i == 1 && key != Word(-1) && a.r(3) == people + key * 112 &&
                                a.r(4) == (team == 4 ? club : 0) && a.r(5) == Word(-40) && a.r(6) == 80 &&
                                a.r(7) == 251, "Bonus after recording the winner");
                } else if (target == 0x10442fd0) {
                    require(i == (key == Word(-1) ? 1u : 2u) && a.r(3) == award && a.r(4) == slot &&
                                a.u32(row) == key && a.u32(row + 4) == team, "Publish even an inactive slot");
                    a.put32(row, 5);
                    a.put32(row + 4, team == 4 ? Word(-1) : 4);
                } else {
                    require(target == 0x103854f0 && a.r(3) == records && a.r(4) == people + 5 * 112 &&
                                a.r(5) == (team == 4 ? 0 : club) && a.r(6) == prize && a.r(7) == (month & 255) &&
                                a.r(8) == year, "History reloads published IDs but keeps the original date");
                }
                return 19;
            };
            auto after = suite.compare(*s, owner::registerWinner, {.reply = service, .repeat_unobserved = true});
            Cpu a(*after);
            require(a.r(3) == (matched ? 19 : std::uint16_t(year)) && a.u32(row) == (matched ? 5u : 3u),
                    "Calendar lookup result");
            if (slot == 11 && matched && key == 3 && team != Word(-2))
                for (unsigned i : {1u, 2u, 3u}) suite.compare(*s, owner::registerWinner, {.reply = service, .stop_at = i});
        }
}

auto story(bool wrap, int role, bool player, bool list, int audience, Word salt) {
    auto s = contest(0x10442fd0);
    Cpu c(*s);
    c.set(4, 0xab00000b);
    c.put8(person + 0x62, role);
    c.put32(cells + 16, salt);
    if (wrap) c.put32(cells + 24, samples + 2);
    if (!player) c.put32(person + 0x14, 0);
    if (!list) c.put32(cells + 28, 0);
    if (!audience) c.put32(award + 8, 0);
    if (audience != 2) c.put32(award + 12, 0);
    c.put32(club + 0x30, audience == 2 ? division : 0);
    c.put32(club + 584 + 0x30, 8);
    return s;
}

void publication() {
    for (bool wrap : {false, true}) for (bool player : {false, true}) for (bool list : {false, true})
        for (int audience : {0, 1, 2}) for (int role : {-1, 0, 12, 13}) for (Word salt : {8u, 0x80000001u}) {
            auto s = story(wrap, role, player, list, audience, salt);
            const Word variant = Word(std::int32_t(wrap ? 5u + 15 : 9u + salt) % 3);
            const std::array<Word, 15> payload{71, 72, 3, 100, 101, 102, 4, 11, 2001, 0x420e9, variant,
                                                Word(!player), Word(-12), 0x401, Word(role == 12)};
            const Reply service = [=](State& state, Word target, unsigned i) -> Word {
                Cpu a(state);
                constexpr Word item = stack - 0x1c0 + 0xb0;
                switch (target) {
                case 0x102bdf90:
                    require(i == 1 && a.r(3) == item && a.r(4) == 27 && a.r(5) == 0, "Monthly news item");
                    break;
                case 0x102cb4b0:
                    require(a.r(3) == item && a.r(5) == payload.at(a.r(4)), "News field " + std::to_string(a.r(4)));
                    a.put32(item + a.r(4) * 4, a.r(5));
                    a.put32(item + 64, a.u32(item + 64) | (1u << a.r(4)));
                    break;
                case 0x1077b770:
                    require(wrap && a.u32(cells + 24) == samples, "Reset pool before generating the salt");
                    return 0xabc0000f;
                case 0x10117490:
                    require(player && a.r(3) == skills, "Player position");
                    return 0xaaaafff4;
                case 0x100d71a0:
                    require(player && a.r(3) == person && a.r(4) == club, "Player traits");
                    return 0x401;
                case 0x103fc710:
                    require(list && player && a.r(3) == market && a.r(4) == person && a.r(5) == 0x48 &&
                                a.r(6) == stack - 0x1c0 + 0x38 && a.r(7) == 30, "Candidate recipients");
                    a.put32(a.r(6), club);
                    a.put32(a.r(6) + 4, club + 584);
                    return 0x102;
                default:
                    require(a.r(3) == news && a.r(4) == item, "Post completed item");
                    if (target == 0x102cc140) {
                        require(player && list && a.r(5) == club + 584, "Only outside clubs get extra copies");
                        a.put32(item + 68, a.u32(item + 68) + 1);
                    } else {
                        require(audience && target == (audience == 2 ? 0x102cc280u : 0x102cc400u) &&
                                    a.r(5) == (audience == 2 ? division : 43), "Primary audience");
                        a.put32(item + 72, a.u32(item + 72) + 1);
                    }
                }
                return 0;
            };
            auto after = suite.compare(*s, owner::publish, {.reply = service, .repeat_unobserved = true});
            Cpu a(*after);
            constexpr auto item = stack - 0x1c0 + 0xb0;
            require(a.u32(item + 64) == (player ? 0x7fffu : 0x4fffu) && a.u32(item + 68) == Word(player && list) &&
                        a.u32(item + 72) == Word(audience != 0) && a.u32(cells + 24) == samples + (wrap ? 0 : 2) &&
                        a.u32(cells + 16) == (wrap ? 15u : salt), "Payload and delivery counts");
            if (wrap && player && list && audience == 2 && role == 12 && salt == 8)
                for (unsigned i = 1; i <= 22; ++i) suite.compare(*s, owner::publish, {.reply = service, .stop_at = i});
        }
}

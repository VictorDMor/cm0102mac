// Included in the startup checker's fixture namespace.
void startDates() {
    std::mt19937 random(seed);
    for (unsigned test = 0; test < 13; ++test) {
        auto s = leagueInput(0x1034e8a0, random());
        Cpu c(*s);
        constexpr Word start = order + 0x300, region = order + 0x340, chosen = nations + 4 * 0x128;
        c.put32(toc - 0x7a9c, start);
        c.put32(toc - 0x7a70, cell(-0x7a70));
        c.put32(cell(-0x7a70), 3);
        c.put32(chosen + 0x74, region);
        c.put32(region + 8, test == 1 ? 2 : 3);
        c.put32(cell(-0x64c4), test == 0 ? pool : test >= 8 ? 0 : chosen);
        c.put32(start, random());
        c.put32(start + 4, random());
        const auto descriptor = countries + 4 * 0x4c;
        c.put16(descriptor + 0x2c, test == 2 ? 242 : test == 3 ? 243 : 244);
        c.put16(descriptor + 0x2e, test == 5 ? 2002 : 2001);
        c.put8(descriptor + 0x30, 5);
        if (test >= 9) c.put8(chosen + 0x120, 0);
        if (test >= 10) c.put8(nations + 5 * 0x128 + 0x120, 0);
        if (test == 11) c.put8(nations + 33 * 0x128 + 0x120, 6);
        if (test == 12) c.put32(countries + 33 * 0x4c, 0);
        // Mutate the first constructor's result year to exercise both
        // cross-year comparisons even though the real call requests 2001.
        const Reply date = [=](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            require(target == 0x107156f0 && cpu.r(4) == 1 && cpu.r(5) == 8 && cpu.r(6) == 2001 &&
                        cpu.r(7) == Word(-1),
                    "Start date limit");
            const auto at = cpu.r(3);
            cpu.put16(at, 243);
            cpu.put16(at + 2, n == 1 && test == 6 ? 2000 : n == 1 && test == 7 ? 2002 : 2001);
            cpu.put32(at + 4, 0x06070809);
            return at;
        };
        check_return(suite, *s, setup_start::selectStartDate, date);
    }
}

void seasonMenus() {
    std::mt19937 random(seed);
    for (unsigned test = 0; test < 8; ++test) {
        const Word mutation = random();
        auto s = leagueInput(0x103373a0, mutation);
        Cpu c(*s);
        for (int slot : {-0x7a5c, -0x7a58})
            c.put32(toc + slot, cell(slot));
        const Word total = std::array{1u, 2u, 12u, 13u, 22u, 32u, 33u, 34u}[test];
        const Word incoming = std::array{1u, 0u, 8u, 33u, 65u, 0u, 0u, 0u}[test];
        c.set(22, incoming);
        c.put32(cell(-0x62b4), total);
        const bool matched = test < 3 || test >= 5;
        const Word chosen = matched ? nations + (total - 1) * 0x128 : 0;
        c.put32(cell(-0x64c4), chosen);
        for (Word i = 0; i < 34; ++i) {
            const auto descriptor = countries + i * 0x4c;
            c.put8(order + i, i);
            c.put32(descriptor, i == 33 && total < 34 ? 0 : nations + i * 0x128);
            c.put8(nations + i * 0x128 + 0x120, i < total ? (i % 2 ? 2 : 6) : 1);
            c.put8(descriptor + 0x18, i % 2);
            c.put16(descriptor + 0x2e, i == 1 ? 1999 : random());
        }
        const Reply services = [=](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            switch (target) {
            case 0x10773320:
            case 0x10773420:
            case 0x10712d00:
            case 0x10355cf0:
            case 0x10355d30:
            case 0x10744250:
            case 0x102a1070:
            case 0x10727890:
            case 0x107442f0:
            case 0x1074b0a0:
                return mutation ^ n;
            case 0x10192f30:
                return order;
            case 0x1073eb00:
                return test & 1;
            case 0x1077b720:
                cpu.put32(cpu.r(3), cpu.r(5));
                return cpu.r(3);
            case 0x1074a650: {
                const auto first = cpu.u32(cpu.sp() + 0x38);
                const Word bit = matched ? total - 1 : incoming % 64;
                require(cpu.r(10) == total && cpu.u32(cpu.sp() + 0x3c) == (bit < 32 ? 1u << bit : 0),
                        "Season selection mask");
                for (Word i = 0; i < total; ++i) {
                    const auto choice = first + i * 0xd4;
                    require(cpu.u32(choice + 0xcc) == 15 && cpu.u32(choice + 0xd0) == nations + i * 0x128,
                            "Season command or country");
                }
                return 0;
            }
            default:
                throw std::runtime_error("Season dependency " + hex_address(target));
            }
        };
        check_return(suite, *s, setup_start::buildSeasons, services);
    }
}
void seasonEvents() {
    std::mt19937 random(seed);
    for (int action : {15, -3, 69})
        for (int flow = 0; flow < 8; ++flow) {
            auto s = leagueInput(0x10337620, random());
            Cpu c(*s);
            const Word control = dialog + 0xba864 + 2 * 0x17c;
            c.set(3, flow == 0 ? Word(-1) : 0x12340002);
            c.put32(control + 8, flow == 1 ? 0 : Word(action));
            c.put32(control + 0x48, nations);
            c.put16(manager + 0x25819e, action);
            c.put32(cell(-0x64c4), pool);
            c.put8(cell(-0x63cc), flow == 2);
            c.put8(cell(-0x63d0), flow == 3);
            c.put8(cell(-0x62b0), flow >= 5);
            const Reply service = [=](State& st, Word target, unsigned n) -> Word {
                Cpu cpu(st);
                switch (target) {
                case 0x10343630:
                    require(cpu.u8(cell(-0x743c)) == 1, "Start flag");
                    return flow == 2 || flow == 3 || flow == 4 || flow == 7 ? 0x100 : 1;
                case 0x10340d40:
                case 0x103410b0:
                case 0x10338a90:
                case 0x10339920:
                    return n;
                case 0x10354fe0:
                    return flow == 5 ? 0 : 0xab;
                case 0x102a54b0:
                    return flow % 2;
                case 0x102a83a0:
                    return flow == 0 ? 0 : Word(-2);
                default:
                    return common(cpu, target, Load::complete, false);
                }
            };
            check_return(suite, *s, setup_start::handleSeasonEvent, service, action == -3 && flow == 7 ? 6 : 0);
        }
}

// Included in the startup checker's fixture namespace.
void teamEvents() {
    std::mt19937 random(seed);
    for (int index : {-1, 0, 1}) {
        for (int test : {31, 32, -3, -2, 2005, 2000, 0}) {
            const bool same = test == 32;
            const auto action = same ? 31 : test;
            auto s = leagueInput(0x1033bb70, random());
            Cpu c(*s);
            const auto control = dialog + 0xba864 + Word(index) * 0x17c;
            c.set(3, 0x12340000u | std::uint16_t(index));
            if (index != -1) {
                c.put32(control + 8, index ? 0x12340000u | std::uint16_t(action) : 0);
                c.put32(control + 0x48, nations + 0x128);
            }
            c.put16(manager + 0x25819e, index == 1 ? 0 : action);
            const Reply service = [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70:
                    if (cpu.r(4) == 2) return 0xffff8001;
                    if (index == 1) cpu.put32(control + 0x48, nations + 0x250);
                    return same ? (index == -1 ? 0 : nations + 0x128) : nations;
                case 0x10743510:
                    return 7;
                case 0x1073f1e0:
                    if (cpu.r(4) == 0)
                        require(cpu.r(5) == (index == -1  ? 0
                                             : index == 1 ? nations + 0x250
                                                          : nations + 0x128),
                                "Country payload reload");
                    break;
                case 0x102a54b0:
                    return action == 2005 ? Word(-4) : 0;
                case 0x102a83a0:
                    return action == 0 ? 0 : Word(-2);
                }
                return identityService(state, target, n);
            };
            check_return(suite, *s, setup_start::handleTeamEvent, service);
        }
    }
}

void teamScreens() {
    std::mt19937 random(seed);
    constexpr Word clubs = fixture + 0x50000, items = clubs + 0x3000;
    struct Case {
        int playable, groups, total;
        bool missing = false;
    };
    constexpr Case cases[] = {{1, 0, 6}, {1, 0, 6, true}, {0, 0, 0, true}, {2, 1, 6}, {3, 2, 6}, {3, 2, 6, true},
                              {2, 0, 3}, {1, 0, 1},       {1, 0, 6},       {2, 1, 6}, {3, 2, 6}, {1, 0, 6}};
    for (Word i = 0; i < std::size(cases); ++i) {
        const auto test = cases[i];
        auto s = leagueInput(0x1033b370, random());
        Cpu c(*s);
        s->memory.map(clubs, 0x4000);
        for (int slot : {-0x7b50, -0x7bd4, -0x7bcc, -0x4e98, -0x7be8, -0x7b0c})
            c.put32(toc + slot, cell(slot));
        c.put32(cell(-0x4e98), random());
        c.put16(cell(-0x4e98) + 4, random());
        c.put32(cell(-0x62b4), test.playable);
        c.put32(cell(-0x7b50), test.total);
        c.put32(cell(-0x7be8), clubs);
        c.put8(nations + 0x120, 2);
        c.put32(nations + 0x74, pool);
        for (int j = 0; j < test.total; ++j) {
            c.put32(clubs + j * 0x248 + 0x2c, j == 1 ? nations + 0x128 : nations);
            c.put32(clubs + j * 0x248 + 0x30, pool + 32 * j);
        }
        const Reply services = [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073ef70:
                return cpu.r(4) ? 4 : test.missing ? 0 : nations;
            case 0x10192f30:
                return order;
            case 0x101933f0:
                return 0x100u | test.groups;
            case 0x101934f0:
                return cpu.r(4) == nations ? 0 : 1;
            case 0x1076d470:
                return 14;
            case 0x107198c0:
                return i == 2 ? Word(-1) : 3;
            case 0x10775130:
                require(cpu.r(3) == Word(test.total * 4), "Club pointer storage");
                return i == 8 ? 0 : items;
            case 0x100d3c40:
                return cpu.r(3) == clubs + 2 * 0x248 ? 0x100 : 0xff;
            case 0x100c7d00:
                // A changed second answer exercises the defensive label path.
                if (cpu.lr() == 0x1033b9dc) return i == 7;
                return cpu.r(3) == clubs + 3 * 0x248;
            case 0x10768300: {
                const auto size = cpu.r(4);
                require(cpu.r(3) == items && size == (test.missing ? 0 : test.total == 6 ? 3 : 1), "Club filter");
                if (size > 1) {
                    const auto last = items + 4 * (size - 1), first = cpu.u32(items);
                    cpu.put32(items, cpu.u32(last));
                    cpu.put32(last, first);
                }
                return 0;
            }
            case 0x1014c2e0:
                return cpu.r(3) == clubs;
            case 0x10775170:
                require(cpu.r(3) == items, "Club storage released");
                return 0;
            case 0x1073eb00:
                return i % 2;
            }
            return identityService(state, target, n);
        };
        check_return(suite, *s, setup_start::buildTeams, services, i == 11 ? 16 : 0);
    }
}

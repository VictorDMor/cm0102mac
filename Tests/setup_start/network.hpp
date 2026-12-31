// Included in the startup checker's fixture namespace. The session,
// display and transport replies are local to each side of the comparison.
constexpr Word sessionBase = fixture + 0x60000, serverCount = sessionBase + 0xc35c4,
               serverNames = fixture + 0x44000, gameName = fixture + 0x44800;
auto networkInput(Word entry, Word mutation) {
    auto s = controlInput(entry, mutation);
    Cpu c(*s);
    for (int slot : {-0x4e58, -0x4e5c, -0x4e60, -0x4e64, -0x4e68, -0x4e6c, -0x7bd8, -0x7b5c})
        c.put32(toc + slot, cell(slot));
    s->memory.map(sessionBase + 0xc3000, 0x1000);
    c.put32(toc - 0x4e70, serverNames);
    c.put32(toc - 0x4e1c, gameName);
    c.put16(toc - 0x38b4, mutation);
    c.put32(manager + 0x2c64, sessionBase);
    c.put16(serverCount, 3);
    c.put8(cell(-0x743c), 0);
    c.put8(cell(-0x62ac), 1);
    c.put8(cell(-0x62b0), 1);
    storeText(c, pool + 0x319, "discover");
    storeText(c, gameName, "test");
    return s;
}
void networkAction(Cpu& c, int index, int action) {
    c.set(3, 0xabc00000u | std::uint16_t(index));
    c.put16(manager + 0x25819e, index == 1 ? 0 : action);
    if (index >= 0) {
        const Word row = dialog + 0xba86c + Word(index) * 0x17c;
        c.put32(row, 0x33440000u | (index == 1 ? std::uint16_t(action) : 0));
        storeText(c, row + 0x70, "chosen");
    }
}
Word networkReply(State& state, Word target, unsigned n) {
    Cpu c(state);
    switch (target) {
    case 0x10745960:
        require(c.r(3) == sessionBase && !c.u16(serverCount) && c.r(5) == 9 && c.r(6) == 0x1a0b &&
                    !c.r(7) && !c.r(8) && !c.r(9), "Discovery arguments");
        return 1;
    case 0x10739ef0:
        require(c.r(3) == serverNames && c.r(4) == serverCount + 2 && c.r(5) == 500, "Server name copy");
        for (Word i = 0; i < c.r(5); ++i) c.put8(serverNames + i, c.u8(serverCount + 2 + i));
        return serverNames;
    case 0x1077dbf0:
        if (c.r(4)) storeText(c, c.r(3), readText(c, c.r(4)));
        return c.r(3);
    default:
        return identityService(state, target, n);
    }
}

void networkOpeners() {
    std::mt19937 random(seed);
    for (Word entry : {0x10337850u, 0x10337c00u, 0x10338300u}) {
        for (Word result : {0u, 1u, 0x100u, 0xffu}) {
            auto s = networkInput(entry, random());
            Cpu(*s).set({{3, 0xffff0080}, {4, 0x7fff0001}});
            auto body = entry == 0x10337850 ? setup_start::openNetworkMenu :
                        entry == 0x10337c00 ? setup_start::openHostName : setup_start::openGameList;
            check_return(suite, *s, body, [=](State& state, Word target, unsigned n) {
                Cpu c(state);
                if (target == 0x1073e4b0) return result;
                const auto value = entry == 0x10338300 ? 0 : c.r(4) ? 1 : Word(-128);
                require(target == 0x1073f1e0 && c.r(5) == value && !c.r(6), "Network history");
                return networkReply(state, target, n);
            });
        }
    }
}
void networkForms() {
    std::mt19937 random(seed);
    for (Word mode = 0; mode < 5; ++mode) {
        auto s = networkInput(0x10337890, random());
        check_return(suite, *s, setup_start::buildNetworkMenu, [=](State& state, Word target, unsigned n) {
            Cpu c(state);
            if (target == 0x1074a650) {
                const auto start = c.u32(c.sp() + 0x38);
                for (Word i = 0; i < 4; ++i)
                    require(c.u32(start + i * 0xd4) == 0xffff0000 && c.u32(start + i * 0xd4 + 0xcc) == i + 16,
                            "Network choices");
            }
            if (target == 0x1073eb00) return mode & 1;
            return networkReply(state, target, n);
        }, mode == 4 ? 10 : 0);
    }
    for (Word mode = 0; mode < 5; ++mode) {
        auto s = networkInput(0x10337ca0, random());
        Cpu c(*s);
        if (mode & 1) c.put32(manager + 0x2c64, 0);
        if (mode & 2) c.put8(gameName, 0);
        check_return(suite, *s, setup_start::buildHostName, [=](State& state, Word target, unsigned n) {
            Cpu cpu(state);
            require(!cpu.u8(cell(-0x62ac)) && !cpu.u8(cell(-0x62b0)), "Network launch flags");
            if (target == 0x10719740) {
                require(cpu.u32(cpu.sp() + 0x50) == gameName && cpu.u32(cpu.sp() + 0x58) == 20, "Host editor");
                if (mode == 3) cpu.put16(gameName, 0x4100);
            }
            if (target == 0x1073eb00) return mode & 1;
            return networkReply(state, target, n);
        }, mode == 4 ? 9 : 0);
    }
}

void networkChoices() {
    std::mt19937 random(seed);
    for (int index : {-1, 0, 1}) {
        for (int action : {16, 17, 18, 19, -3, 40, 41, 42}) {
            auto s = networkInput(0x103379f0, random());
            Cpu c(*s);
            networkAction(c, index, action);
            check_return(suite, *s, setup_start::handleNetworkMenu, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                if (target == 0x10337c00)
                    require(cpu.r(3) == (action != 16) && cpu.r(4) == (action == 17), "Host options");
                if (target == 0x10338300) require(action == 19, "Join option");
                if (target == 0x102a54b0) return action == 40 ? Word(-4) : 0;
                if (target == 0x102a83a0) return action == 41 ? Word(-2) : 0;
                return networkReply(state, target, n);
            });
        }
    }
}

void networkGames() {
    std::mt19937 random(seed);
    struct Case {
        int total;
        int inherited;
        bool open = true, connect = false, buffer = true;
        unsigned stop{};
    };
    constexpr Case cases[] = {{0, 9}, {1, 0}, {6, 8}, {7, 2}, {10, 0}, {-2, 2}, {4, 1, true, false, false},
                              {3, 1, false, true}, {0, 0, false}, {0, 3, false}, {0, -2, false},
                              {0, 0, false, true, true, 3}};
    for (const auto test : cases) {
        auto s = networkInput(0x10338370, random());
        Cpu c(*s);
        c.set(20, 0xa5a50000u | std::uint16_t(test.inherited));
        c.put32(manager + 0x2c64, test.open ? sessionBase : 0);
        c.put16(serverCount, test.total);
        if (!test.buffer) c.put32(toc - 0x4e70, 0);
        if (!test.total) c.put8(gameName, 0);
        for (Word i = 0; i < 10; ++i) storeText(c, serverCount + 2 + i * 50, "Game" + std::to_string(i));
        const auto expected = test.open ? (test.buffer ? test.total : 0) : test.connect ? 0 : test.inherited;
        unsigned rows = 0, blanks = 0, snapshots = 0;
        check_return(suite, *s, setup_start::buildGameList, [&](State& state, Word target, unsigned n) {
            Cpu cpu(state);
            if (target == 0x1073f450 && test.connect) cpu.put32(manager + 0x2c64, sessionBase);
            if (target == 0x107444e0) {
                const auto index = cpu.r(6);
                require(cpu.u32(cpu.sp() + 0x40) == 23 && cpu.u32(cpu.sp() + 0x44) == serverNames + index * 50,
                        "Game row payload");
                if (!test.open && !test.connect)
                    require(!cpu.u8(cpu.u32(cpu.sp() + 0x44)), "Failed session should have no names");
                ++rows;
            }
            if (target == 0x107445a0 && cpu.lr() == 0x103386f0) ++blanks;
            if (target == 0x1073f1e0) {
                require(!cpu.r(4) && cpu.r(5) == Word(expected), "Cached game count");
                ++snapshots;
            }
            if (target == 0x1073eb00) return Word(test.total & 1);
            return networkReply(state, target, n);
        }, test.stop);
        if (!test.stop) {
            const auto lines = unsigned(std::max(expected, 0));
            require(snapshots == 2 && rows == lines * 2 && blanks == 2 * (std::max(6u, lines) - lines),
                    "Advertised and empty rows");
        }
    }
}
void networkGameCommands() {
    enum Flow { refresh, offline, stale, edit, select, empty, join, retry, dropped, cancel, menu, command, ignored };
    std::mt19937 random(seed);
    for (int index : {-1, 0, 1}) {
        for (Flow flow : {refresh, offline, stale, edit, select, empty, join, retry, dropped, cancel, menu, command, ignored}) {
            auto s = networkInput(0x10338750, random());
            Cpu c(*s);
            const auto action = flow <= offline ? 21 : flow == edit ? 22 : flow == select ? 23 :
                                flow <= dropped ? -3 : flow == cancel ? -2 : 98;
            networkAction(c, index, action);
            if (flow == offline) c.put32(manager + 0x2c64, 0);
            if (flow == empty) c.put8(gameName, 0);
            check_return(suite, *s, setup_start::handleGameList, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70: return flow == stale ? 2 : flow <= offline ? 0 : 0xabbc0003;
                case 0x1077dbf0:
                    require(flow == select && cpu.r(3) == gameName &&
                                cpu.r(4) == (index == -1 ? 0u : dialog + 0xba8dc + Word(index) * 0x17c),
                            "Selected game text");
                    break;
                case 0x10354fe0:
                    require(cpu.r(3) == 1 && cpu.r(4) == gameName, "Join request");
                    if (flow == dropped) cpu.put32(manager + 0x2c64, 0);
                    return flow == join ? 0 : Word(-4);
                case 0x102a54b0: return flow == menu ? Word(-5) : 0;
                case 0x102a83a0: return flow == command ? Word(-2) : 0;
                }
                return networkReply(state, target, n);
            });
        }
    }
}

void networkSessions() {
    std::mt19937 random(seed);
    enum Outcome { noName, noSession, rejected, unload, ready, stop };
    for (Word mode : {0u, 1u, 0x100u, 0xffffffffu}) {
        for (Outcome outcome : {noName, noSession, rejected, unload, ready, stop}) {
            auto s = networkInput(0x10354fe0, random());
            Cpu c(*s);
            c.set({{3, mode}, {4, outcome == noName ? 0 : gameName}});
            if (outcome == noSession) c.put32(manager + 0x2c64, 0);
            c.put32(cell(-0x7b5c), outcome == unload ? staff : 0);
            const bool join = mode & 0xff;
            check_return(suite, *s, setup_start::connectSession, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x10718e20:
                    require(cpu.r(3) == manager + 0x12d6b0 && cpu.r(4) == (join ? 1 : 16) &&
                                cpu.u8(manager + 0x2c5e) == !join, "Session capacity");
                    break;
                case 0x1073a2a0:
                    require(cpu.r(3) == sessionBase && cpu.r(4) == mode && cpu.r(5) == gameName, "Session mode");
                    return outcome == ready ? 0xff : 0x100;
                case 0x1034dea0:
                    require(outcome == unload && !cpu.r(3), "Unexpected session cleanup");
                    break;
                case 0x100f05a0:
                    require(cpu.r(7) == Word(cpu.i16(cell(-0x7bc8))) && cpu.r(8) == Word(cpu.i16(cell(-0x7a80))),
                            "Session warning colours");
                    break;
                }
                return networkReply(state, target, n);
            }, outcome == stop ? 4 : 0);
        }
    }
}

void hostCommands() {
    std::mt19937 random(seed);
    enum Choice { edit, newGame, quick, saved, empty, cancel, menu, other, ignored };
    for (int index : {-1, 0, 1}) {
        for (Choice choice : {edit, newGame, quick, saved, empty, cancel, menu, other, ignored}) {
            auto s = networkInput(0x10337e20, random());
            Cpu c(*s);
            const auto action = choice == edit ? 20 : choice <= empty ? -3 : choice == cancel ? -2 : 40;
            networkAction(c, index, action);
            c.put8(cell(-0x62b0), 0);
            if (choice == empty) c.put8(gameName, 0);
            check_return(suite, *s, setup_start::handleHostName, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70:
                    return 0xff00u | (cpu.r(4) ? choice == quick : choice == quick || choice == saved);
                case 0x10746280: return path;
                case 0x10335330: require(choice == newGame && cpu.u8(cell(-0x62b0)), "Host new game"); break;
                case 0x100edf20:
                    require((choice == quick || choice == saved) && cpu.u8(cell(-0x62b0)) &&
                                cpu.u32(cpu.sp() + 0x3c) == (choice == quick ? 4 : 5) &&
                                cpu.r(6) == (choice == quick ? cell(-0x4e34) : preferences + 12) &&
                                cpu.r(8) == (choice == quick ? 0 : preferences + 0x10c), "Host file options");
                    break;
                case 0x102a54b0: return choice == menu ? Word(-4) : 0;
                case 0x102a83a0: return choice == other ? Word(-2) : 0;
                }
                return networkReply(state, target, n);
            });
        }
    }
    enum LoadResult { unrelated, noFile, disk, memory, fatal, vacant, failed, prompt, refused, proceed, stopped };
    for (Word kind : {4u, 5u}) {
        for (LoadResult result : {unrelated, noFile, disk, memory, fatal, vacant, failed, prompt, refused, proceed, stopped}) {
            auto s = networkInput(0x10337e20, random());
            Cpu c(*s);
            c.put8(manager + 0x2c5f, 1);
            c.put32(manager + 0x2581a0, result == unrelated ? 6 : kind);
            if (result == noFile) c.put32(manager + 0x2581a4, 0);
            c.put8(cell(-0x63cc), result == disk);
            c.put8(cell(-0x63d0), result == memory);
            networkAction(c, 1, 20);
            check_return(suite, *s, setup_start::handleHostName, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70: return 1;
                case 0x10346bc0:
                    require(cpu.r(3) == path && !cpu.u32(manager + 0x2581a0) && !cpu.u32(manager + 0x2581a4),
                            "Host file not consumed");
                    return result <= fatal ? 0x100 : 0xff;
                case 0x10773610: require(cpu.r(3) == path, "Release host file"); break;
                case 0x10340d40:
                case 0x103410b0:
                    require((target == 0x10340d40) == (result == disk) && cpu.r(3) == (kind == 5), "Host file warning");
                    break;
                case 0x1076f7d0: require(!cpu.u8(cell(-0x7bac)), "Host fatal flag"); break;
                case 0x103556e0: return result == vacant || result == failed ? 0 : 1;
                case 0x10354eb0: return result == proceed ? 0x100 : 0xff;
                case 0x10354fe0:
                    require(!cpu.r(3) && cpu.r(4) == gameName, "Host session name");
                    return result == failed || result == refused ? Word(-4) : 0;
                }
                return networkReply(state, target, n);
            }, result == stopped ? 6 : 0);
        }
    }
}

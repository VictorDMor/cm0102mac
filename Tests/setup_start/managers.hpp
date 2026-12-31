// Included in the startup checker's fixture namespace.
constexpr Word managerTable = fixture + 0x44000, humanTable = staff + 0x300;
constexpr Word managerSlot(Word i) { return managerTable + (17 - i) * 0x70; }
auto managerInput(Word entry, Word mutation) {
    auto s = identityInput(entry, mutation);
    Cpu c(*s);
    c.put32(cell(-0x7be0), managerTable);
    c.put32(cell(-0x7be4), 18);
    c.put16(toc - 0x38b0, mutation);
    c.put32(humanTable + 8, 0);
    c.put32(humanTable + 12, 0);
    c.put8(cell(-0x745c), 0);
    for (Word i = 0; i < 18; ++i)
        c.put8(managerSlot(i) + 0x6b, i < 16 ? 5 : 0);
    return s;
}

void managerSlots() {
    std::mt19937 random(seed);
    for (Word i = 0; i <= 16; ++i) {
        auto s = managerInput(0x103554f0, random());
        Cpu c(*s);
        c.put8(managerSlot(i) + 0x6b, 0);
        if (i < 16) c.put8(managerSlot(i + 1) + 0x6b, 0);
        check_return(suite, *s, setup_start::freeManagerSlot, {});
    }
    // The search can return null at capacity. Inject that result into
    // the identity opener with an empty current group. Both versions
    // consume it as a staff pointer before reaching the date service.
    {
        auto s = managerInput(0x10339920, random());
        Cpu(*s).put32(activeStaff, 0);
        check_return(suite, *s, setup_start::openIdentity, [](State&, Word target, unsigned n) {
            require(target == 0x103554f0 && n == 1, "Unexpected service after a full manager list");
            return 0u;
        }, 0, true);
    }
    for (bool count : {false, true}) {
        for (bool interrupt : {false, true}) {
            auto s = managerInput(count ? 0x103556e0 : 0x103554f0, random());
            Cpu(*s).put32(cell(-0x7be0), 0);
            check_return(suite, *s, count ? setup_start::countManagers : setup_start::freeManagerSlot,
                         [=](State& state, Word target, unsigned n) {
                Cpu c(state);
                if (target == 0x1077b720) require(c.r(8) == (count ? 0x349au : 0x3475u), "Missing staff table");
                return identityService(state, target, n);
            }, interrupt ? 4 : 0);
        }
    }
    for (Word mode : {0u, 1u, 0x100u, 0xffu}) {
        for (Word count : {0u, 3u, 16u}) {
            auto s = managerInput(0x103556e0, random());
            Cpu c(*s);
            c.set(3, mode);
            c.put8(managerSlot(16) + 0x6b, 1);
            for (Word i = 0; i < count; ++i) c.put8(managerSlot(i) + 0x6b, 1);
            check_return(suite, *s, setup_start::countManagers, [=](State& state, Word target, unsigned n) {
                Cpu cpu(state);
                require(target == 0x1073fdf0 && (mode & 255) && cpu.r(3) == manager, "Disabled screen filter");
                if (mode == 0xff && n == 1) cpu.put32(cell(-0x7be4), 17);
                return cpu.r(4) == managerSlot(1) ? 0x100u : 0xffu;
            });
        }
    }
}

void managerCommands() {
    std::mt19937 random(seed);
    for (Word answer : {0u, 1u, 0x100u, 0xffu}) {
        auto s = managerInput(0x10338a90, random());
        check_return(suite, *s, setup_start::openManagerList, [=](State& state, Word target, unsigned n) {
            Cpu c(state);
            if (target == 0x1073e4b0) return answer;
            require(target == 0x1073f1e0 && c.r(4) < 5 && !c.r(5) && !c.r(6), "Manager list history");
            return identityService(state, target, n);
        });
    }
    enum Flow { direct, password, back, leave, inGame, menu, command, ignored };
    const auto run = [&](int index, Flow flow, unsigned stale = 5) {
        auto s = managerInput(0x10339690, random());
        Cpu c(*s);
        const Word action = flow == direct || flow == password ? 24 :
                            flow == back ? 0xfffe : flow == leave || flow == inGame ? 25 : 41;
        c.set(3, 0x54320000 | std::uint16_t(index));
        c.put16(manager + 0x25819e, index == 1 ? 0 : action);
        if (index >= 0) {
            const auto row = dialog + 0xba86c + Word(index) * 0x17c;
            c.put32(row, 0xf0000000u | (index == 1 ? action : 0));
            c.put32(row + 0x40, staff);
        }
        c.put8(cell(-0x745c), flow == inGame ? 0xff : 0);
        if (flow == direct) c.put8(secret, 0);
        c.put32(humanTable + 8, 2);
        c.put32(humanTable + 12, 3);
        check_return(suite, *s, setup_start::handleManagerList, [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x103556e0: return cpu.r(3) ? 1 : 7;
            case 0x1073ff80: return 0xaffffffe;
            case 0x1073ef70: {
                const auto slot = cpu.r(4);
                require(slot <= stale && slot < 5, "Stale manager list not invalidated");
                return std::array<Word, 5>{7, Word(-2), 2, 1, 3}[slot] + (slot == stale);
            }
            case 0x1033c2a0:
            case 0x1033c900:
                require((flow == password) == (target == 0x1033c2a0) && cpu.r(3) == (index == -1 ? 0 : staff),
                        "Manager dialog or key");
                break;
            case 0x102a54b0: return flow == menu ? Word(-4) : 0;
            case 0x102a83a0: return flow == command ? Word(-2) : 0;
            }
            return identityService(state, target, n);
        });
    };
    for (unsigned stale = 0; stale < 5; ++stale) run(1, direct, stale);
    for (int index : {-1, 0, 1})
        for (Flow flow : {direct, password, back, leave, inGame, menu, command, ignored})
            run(index, flow);
}

void managerRows() {
    std::mt19937 random(seed);
    // The away, holiday and active sets overlap. Vary the two group
    // lookups independently, including a change during the build.
    for (Word test = 0; test < 12; ++test) {
        auto s = managerInput(0x10338b40, random());
        Cpu c(*s);
        const bool inGame = test == 1 || test == 2 || test == 3;
        const Word people = test < 2 ? 0 : test == 10 ? 16 : test == 11 ? 1 : 4;
        c.put8(cell(-0x745c), inGame);
        c.put32(manager + 0x2c64, inGame ? staff : 0);
        c.put32(humanTable + 8, test == 4 ? 1 : 0);
        c.put32(humanTable + 12, test >= 5 && test <= 8 ? people : 0);
        if (test == 5 || test == 9) c.put8(secret, 0);
        for (Word i = 0; i < people; ++i) {
            const auto at = managerSlot(i);
            c.put8(at + 0x6b, 1);
            c.put32(at + 0x20, i & 1 ? selectedClub : 0);
            c.put32(at + 0x24, i & 2 ? otherClub : 0);
        }
        check_return(suite, *s, setup_start::buildManagerList, [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073c700: return test == 1 ? 0 : test == 2 ? 1 : 3;
            case 0x1076d1e0: return 130;
            case 0x1076d470: return test == 10 ? Word(-18) : 18;
            case 0x103556e0: return cpu.r(3) ? 1 : people;
            case 0x1073ff80: return 0x1254fffe;
            case 0x10147e70: return test >= 5 && test <= 8 ? 0xff : 0x100;
            case 0x10149170: return test == 4 || test == 9;
            case 0x1073ffe0:
                if (cpu.lr() == 0x1033924c) return cpu.r(4) == managerSlot(0) ? 0 : 1;
                if (cpu.lr() == 0x10338f58) return test & 1 ? Word(-1) : 0;
                return test == 5 || test == 6 ? 0x1234ffff : 1;
            case 0x1073ff10: return cpu.r(4);
            case 0x1073fdf0: return test & 1 ? 0xff : 0x100;
            case 0x10727880: return test & 1 ? 0xa00a : 0;
            case 0x1073ea20: return test & 1;
            case 0x1073eb00: return test & 2;
            case 0x10719740: {
                const auto i = cpu.r(10);
                const auto action = cpu.u32(cpu.sp() + 0x58);
                const auto payload = cpu.u32(cpu.sp() + 0x5c);
                const bool available = test == 4 || test == 5 || test == 6 || test == 9;
                require(i < people && action == (available ? 24u : 2005u) &&
                            payload == (available ? managerSlot(i) : i & 1 ? selectedClub : otherClub),
                        "Manager row link");
                break;
            }
            case 0x1073f1e0: {
                const auto i = cpu.r(4);
                require(i < 5 && cpu.r(5) == std::array<Word, 5>{people, Word(-2), cpu.u32(humanTable + 8), 1,
                                                                cpu.u32(humanTable + 12)}[i],
                        "Manager list totals");
                break;
            }
            }
            return identityService(state, target, n);
        }, test == 11 ? 13 : 0);
    }
}

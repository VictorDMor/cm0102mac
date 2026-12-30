// Included in the startup checker's fixture namespace.
constexpr Word countries = fixture + 0x40000, order = fixture + 0x42000;
auto leagueInput(Word entry, Word mutation) {
    auto s = setupInput(entry, mutation);
    Cpu c(*s);
    s->memory.map(countries, 0x6000);
    for (int slot : {-0x797c, -0x6318, -0x741c, -0x62b0, -0x4e1c, -0x4e50, -0x4e54, -0x7be4, -0x7be0, -0x6338,
                     -0x7bd0, -0x7bf4, -0x7bc4})
        c.put32(toc + slot, cell(slot));
    c.put32(toc - 0x7b44, countries);
    c.put32(toc - 0x7bb8, fixture + 0x9800);
    c.put32(cell(-0x7b98), nations);
    c.put32(cell(-0x7b04), 34);
    for (Word i = 0; i < 34; ++i) {
        c.put32(countries + i * 0x4c, nations + i * 0x128);
        c.put32(countries + i * 0x4c + 8, i == 3 ? 0 : pool);
        c.put8(order + i, i);
    }
    c.put32(countries + 2 * 0x4c, 0);
    c.put8(nations + 0x128 + 0x120, 1);
    c.put8(nations + 4 * 0x128 + 0x120, 6);
    c.put8(nations + 5 * 0x128 + 0x120, 2);
    return s;
}
void leagueHelpers() {
    for (Word i = 0; i < 4; ++i) {
        auto s = leagueInput(0x10341730, seed + i);
        Cpu c(*s);
        c.set(3, nations);
        c.put32(cell(-0x7be4), 18);
        c.put32(cell(-0x7be0), countries);
        for (Word j = 0; j < 18; ++j) {
            const Word at = countries + j * 0x70, link = order + j * 0x40;
            c.put8(at + 0x6b, j != 16);
            c.put32(at + 0x24, j == 15 ? 0 : link);
            c.put32(link + 0x2c, j == std::array{17u, 2u, 1u, 11u}[i] ? nations : nations + 0x128);
        }
        check_return(suite, *s, setup_start::nationInUse, {});
    }
    for (Word ret : {0u, 1u, 0x100u, 0xffu}) {
        auto s = leagueInput(0x10337360, seed + ret);
        check_return(suite, *s, setup_start::openNextScreen, [=](State& state, Word target, unsigned) {
            Cpu c(state);
            require(target == 0x1073e4b0 && c.r(3) == manager && c.r(4) == cell(-0x4e50) &&
                        c.r(5) == cell(-0x4e54),
                    "Next screen");
            return ret;
        });
    }
}
struct ActionCase {
    int action;
    Word flags = 0;
    int index = 0;
    bool fallback = false, primary = true, empty = false;
    int limit = 0;
    int active = 1, flow = 0;
    bool onlyLower = false;
};
void changeLeague(ActionCase e, Word mutation, unsigned stop = 0) {
    auto s = leagueInput(0x103366f0, mutation);
    Cpu c(*s);
    c.set(3, Word(e.index));
    const Word control = dialog + 0xba864;
    c.put32(control + 8, e.fallback ? 0 : Word(e.action));
    c.put32(control + 0x48, nations);
    c.put16(manager + 0x25819e, e.action);
    c.put8(nations + 0x120, e.flags);
    c.put32(cell(-0x62b4), e.active);
    c.put32(cell(-0x62b8), 2);
    c.put32(cell(-0x64c4), e.primary ? nations : 0);
    c.put8(cell(-0x741c), e.limit != 1);
    c.put8(cell(-0x745c), e.flow == 1);
    c.put8(cell(-0x63cc), e.flow == 2);
    c.put8(cell(-0x63d0), e.flow == 3);
    c.put8(cell(-0x62b0), e.flow >= 5);
    if (e.onlyLower) {
        c.put8(nations + 0x128 + 0x120, 0);
        c.put8(nations + 5 * 0x128 + 0x120, 0);
    }
    if (e.empty) {
        c.put32(cell(-0x7b04), 0);
        c.put8(nations + 4 * 0x128 + 0x120, 0);
        c.put8(nations + 5 * 0x128 + 0x120, 0);
    }
    if (e.action == -99) c.put32(cell(-0x7b98), 0);
    const Reply service = [=](State& state, Word target, unsigned n) -> Word {
        Cpu cpu(state);
        switch (target) {
        case 0x1073ef70:
            return 0xfffe;
        case 0x10743510:
            return mutation;
        case 0x1073f1e0:
            require(cpu.r(5) == mutation, "Remember scroll");
            return 0;
        case 0x1073b0b0:
            return e.limit == 3 ? 0 : 21;
        case 0x1077dda0:
            return e.limit == 2 ? options : 0;
        case 0x10727890:
            return cpu.r(3);
        case 0x10337360:
        case 0x10340d40:
        case 0x103410b0:
        case 0x10338a90:
        case 0x10339920:
            return mutation;
        case 0x10343630:
            require(cpu.u8(cell(-0x743c)) == 1, "Quick flag");
            return e.flow >= 2 && e.flow <= 4 ? 0 : 1;
        case 0x10354fe0:
            return e.flow == 5 ? 0 : mutation;
        case 0x102a54b0:
            return e.flow ? mutation : 0;
        case 0x102a83a0:
            return mutation ^ n;
        default:
            return common(cpu, target, Load::complete, false);
        }
    };
    Rewrite body = setup_start::handleLeagueEvent;
    if (e.onlyLower)
        body = [](State& state, SemanticDependencyDispatch* port) {
            setup_start::handleLeagueEvent(state, port);
            Cpu after(state);
            require(after.u32(cell(-0x62b4)) == 1 && !after.u32(cell(-0x64c4)) &&
                        after.u8(nations + 4 * 0x128 + 0x120) == 6,
                    "Original background replacement");
        };
    try {
        check_return(suite, *s, body, service, stop, e.index == -1 && e.action >= 12 && e.action <= 56);
    } catch (const std::exception& ex) {
        throw std::runtime_error("League action " + std::to_string(e.action) + " flags " +
                                 std::to_string(e.flags) + " " + ex.what());
    }
}
void leagueEvents() {
    std::mt19937 random(seed);
    for (int action : {-99, 10, 11, 57, 58, 59, 60, 0, 65}) {
        changeLeague({action}, random());
        changeLeague({action, 0, -1}, random());
        changeLeague({.action = action, .fallback = true, .primary = false, .empty = true, .flow = 1}, random());
    }
    for (int action : {12, 13, 14, 56}) {
        for (Word flags : {0u, 1u, 2u, 5u, 6u}) {
            changeLeague({action, flags}, random());
            changeLeague({.action = action, .flags = flags, .primary = false}, random());
            changeLeague({.action = action, .flags = flags, .fallback = true, .empty = true}, random());
        }
        for (int limit : {1, 2, 3})
            changeLeague({.action = action, .limit = limit}, random());
        changeLeague({action, 0, -1}, random());
    }
    for (int active : {0, 1, 2})
        for (int flow = 0; flow <= 6; ++flow)
            changeLeague({.action = -3, .index = -1, .active = active, .flow = flow}, random());
    changeLeague({.action = -3, .flow = 4}, random(), 9);
    changeLeague({-3}, random());
    changeLeague({.action = 10, .primary = false}, random());
    changeLeague({.action = 10, .flags = 1, .primary = false}, random());
    changeLeague({.action = 14, .flags = 2, .active = 2, .onlyLower = true}, random());
}
// With the no-control sentinel, a fallback row action loads a null nation.
// The four zero assignments only reach the unmapped read at 0x120. Compare
// these faults above, separately from the returned paths.
constexpr bool returnedSite(Word pc) {
    return pc != 0x10336ad8 && pc != 0x10336cac && pc != 0x10336e20 && pc != 0x1033702c;
}

void leagueScreens() {
    std::mt19937 random(seed);
    for (unsigned test = 0; test < 12; ++test) {
        const auto mutation = random();
        auto s = leagueInput(0x10335500, mutation);
        Cpu c(*s);
        for (int slot : {-0x4e44, -0x4e48, -0x4e4c}) {
            const Word at = order + 0x200 + (slot + 0x4e4c) * 4;
            c.put32(toc + slot, at);
            for (Word i = 0; i < 9; ++i)
                c.put8(at + i, random());
        }
        for (int slot : {-0x7bd0, -0x7bf4, -0x7bc4})
            c.put16(cell(slot), random());
        c.put8(cell(-0x745c), test & 1);
        c.put8(cell(-0x6318), test & 2);
        c.put8(cell(-0x797c), test & 4);
        c.put8(cell(-0x6338), test >= 10);
        if (test == 11) {
            c.put8(order + 2, 3);
            c.put8(order + 3, 2);
        }
        c.put32(cell(-0x62b4), test == 4 ? 15 : 1);
        c.put32(cell(-0x62b8), test == 6 ? 0 : 3);
        if (test == 9 || test == 10) {
            c.put8(nations + 4 * 0x128 + 0x120, 0);
            if (test == 10) c.put8(nations + 5 * 0x128 + 0x120, 0);
        }
        const Reply services = [=](State& st, Word target, unsigned n) -> Word {
            Cpu cpu(st);
            switch (target) {
            case 0x1073b0b0:
                return test == 2 ? 0 : 112;
            case 0x107198c0:
                return cpu.r(8) == 7 && test == 8 ? Word(-1) : test == 6 ? 0 : n;
            case 0x10192f30:
                return order;
            case 0x10341730:
                return cpu.r(3) == nations + 5 * 0x128;
            case 0x10192d60:
                return test >= 6 ? 0x100 : 1;
            case 0x10727890:
            case 0x1077b720:
                return cpu.r(3);
            case 0x1073eb00:
            case 0x1073ea20:
                return (test >> 1) & 1;
            case 0x10712d00:
            case 0x10355cf0:
            case 0x10355d30:
            case 0x10744250:
            case 0x102a1070:
            case 0x107442f0:
            case 0x107444e0:
            case 0x107445a0:
            case 0x1074b0a0:
            case 0x1073ef70:
            case 0x107145f0:
            case 0x1073f1e0:
                return mutation ^ n;
            default:
                throw std::runtime_error("League screen dependency " + hex_address(target));
            }
        };
        check_return(suite, *s, setup_start::buildLeagues, services);
    }
}

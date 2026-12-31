// Included in the startup checker's fixture namespace.
constexpr Word fameTable = fixture + 0xcc00, categoryOrder = fixture + 0xcd00, dateParts = fixture + 0xce00;
auto fameInput(Word entry, Word mutation) {
    auto s = input(entry, mutation);
    Cpu c(*s);
    for (int slot : {-0x4ec8, -0x4ecc, -0x4ed0, -0x7414, -0x7bec, -0x7bd4, -0x7bcc, -0x7bdc,
                     -0x7bd0, -0x7bf4, -0x7bc4, -0x62c4}) {
        c.put32(toc + slot, cell(slot));
        c.put16(cell(slot), mutation + Word(slot));
    }
    c.put32(cell(-0x7414), fameTable);
    for (Word i = 0; i < 27; ++i) c.put8(categoryOrder + i, i);
    c.put32(dateParts + 12, 0x80000011);
    c.put32(dateParts + 16, 0x10000004);
    c.put32(dateParts + 20, 102);
    s->budget = 500000;
    return s;
}
void fameScreens() {
    std::mt19937 random(seed);
    for (Word reply : {0u, 1u, 0x100u, 0xffu}) {
        auto s = fameInput(0x1033fc60, random());
        unsigned fields = 0;
        check_return(suite, *s, setup_start::openHallOfFame, [&](State& state, Word target, unsigned) {
            Cpu c(state);
            if (target == 0x1073e4b0) {
                require(c.r(4) == cell(-0x4ec8) && c.r(5) == cell(-0x4ecc), "Fame screen callbacks");
                return reply;
            }
            require(target == 0x1073f1e0 && c.r(4) == fields++ % 3 && !c.r(5) && !c.r(6), "Fame history");
            return 0u;
        });
        require(fields == ((reply & 255) ? 6u : 0u), "Fame history count");
    }
    for (Word count : {0u, 1u, 7u, 19u, 20u, 21u, 22u, 99u, 100u}) {
        auto s = fameInput(0x1033fcf0, random());
        Cpu c(*s);
        const auto selected = count % 27;
        const auto noPanel = count == 1;
        c.put8(cell(-0x745c), count % 2 ? 0xff : 0);
        unsigned reads = 0, ordinals = 0, dates = 0, commands = 0;
        check_return(suite, *s, setup_start::buildHallOfFame, [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073ef70:
                return cpu.r(4) ? 9 : 0x3400 + selected;
            case 0x101430a0:
                return categoryOrder;
            case 0x10719740:
                if (cpu.u32(cpu.sp() + 0x58) == 46) {
                    ++commands;
                    require(cpu.u32(cpu.sp() + 0x5c) != selected, "Selected category is clickable");
                }
                break;
            case 0x107198c0:
                return cpu.r(8) == 5 ? (noPanel ? 0xffffu : 0xabcd0005u) : n;
            case 0x101407e0: {
                require(cpu.r(3) == fameTable && cpu.r(4) == selected, "Fame table lookup");
                const auto i = cpu.r(5), out = cpu.r(6);
                ++reads;
                cpu.put32(out + 0x68, i < count ? 9000 - i : 0);
                cpu.put32(out + 0x64, i % 3 == 0 ? 16000000 : i % 3 == 1 ? 0 : Word(-1));
                return out;
            }
            case 0x107467a0:
                ++ordinals;
                require(cpu.r(3) && cpu.r(3) <= 100 && cpu.r(4) == Word(-1), "Fame rank");
                return pool;
            case 0x1077f940:
                require(cpu.u32(cpu.r(3)) == 16000000, "Fame timestamp");
                return dateParts;
            case 0x107158a0:
                require(cpu.r(4) == 17 && cpu.r(5) == 4 && cpu.r(6) == 2002 && cpu.r(7) == Word(-1), "Fame date");
                ++dates;
                break;
            case 0x107145f0:
                require(!noPanel && cpu.r(3) == dialog + 5 * 0xbf0 + 4 && cpu.r(4) == 9, "Fame scroll");
                break;
            case 0x1073ea20: return count & 1;
            case 0x1073eb00: return count & 2;
            }
            return identityService(state, target, n);
        });
        const auto rows = std::max(count, 20u);
        require(reads == 2 * std::min(100u, rows + 1) && ordinals == 2 * rows && commands == 52 &&
                dates == 2 * ((count + 2) / 3), "Fame table length, category choices or dates");
    }
}

void fameEvents() {
    std::mt19937 random(seed);
    for (Word pending : {0u, 40u, 41u, 42u}) {
        for (unsigned mode = 0; mode < 6; ++mode) {
            auto s = fameInput(0x103408d0, random());
            Cpu c(*s);
            c.put8(manager + 0x2c5f, mode == 0 ? 0 : 0xff);
            c.put32(manager + 0x2581a0, pending);
            c.put32(manager + 0x2581a4, mode == 1 ? 0 : path);
            const bool action = (pending == 40 || pending == 41) && mode != 0;
            const bool file = action && mode != 1;
            const bool failed = mode >= 4;
            const bool stop = file && mode == 5;
            unsigned releases = 0, stores = 0, dialogs = 0, attempts = 0;
            check_return(suite, *s, setup_start::handleHallOfFame,
                         [&](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70: return 0;
                case 0x10141500:
                case 0x10141ca0:
                    ++attempts;
                    require(file && cpu.r(3) == fameTable && cpu.r(4) == path &&
                            !cpu.u32(manager + 0x2581a0) && !cpu.u32(manager + 0x2581a4), "Fame path transfer");
                    require(pending == 41 ? target == 0x10141500 && !cpu.r(5) : target == 0x10141ca0,
                            "Fame file operation");
                    return failed ? 0x100 : 0xff;
                case 0x10773610:
                    require(cpu.r(3) == path, "Fame path release");
                    ++releases;
                    break;
                case 0x1077b720:
                    require(cpu.r(8) == (pending == 41 ? 5353u : 5324u), "Fame alert source");
                    break;
                case 0x10769b60:
                    ++dialogs;
                    require(cpu.u8(cell(-0x7bac)) && releases == 2 * dialogs - 1, "Fame first release");
                    break;
                case 0x10141990:
                    ++stores;
                    require(pending == 41 && cpu.r(3) == fameTable && cpu.u8(cell(-0x7bac)) == !failed, "Fame save");
                    return 0;
                case 0x102a54b0:
                    require(cpu.u32(manager + 0x2581a0) == (action ? 0 : pending) &&
                            cpu.u32(manager + 0x2581a4) == (action || mode == 1 ? 0 : path) &&
                            cpu.u8(cell(-0x7bac)) == !(failed && file), "Fame cleanup");
                    return mode == 2 ? 9 : 0;
                case 0x102a83a0:
                    return mode == 3 ? Word(-5) : 0;
                }
                return identityService(state, target, n);
            }, stop ? 7 : 0);
            require(attempts == 2u * file && dialogs == 2u * (file && failed && !stop) &&
                    releases == attempts + dialogs && stores == 2u * (file && pending == 41 && !stop),
                    "Fame file path counts");
        }
    }
    for (Word action : {0u, 46u, 47u, 48u, 0x1002eu, 0xffffu}) {
        for (Word source : {0u, 1u, 2u}) {
            for (bool same : {false, true}) {
                auto s = fameInput(0x103408d0, random());
                Cpu c(*s);
                constexpr Word row = dialog + 0xc0000 + 0x17c;
                c.set(3, source == 0 ? 0x1234ffff : 0x12340001);
                c.put32(row - 0x5794, source == 2 ? action : 0);
                c.put32(row - 0x5754, 0x123400ff);
                c.put16(manager + 0x25819e, source == 2 ? 0 : action);
                unsigned scrolls = 0, changes = 0, browsers = 0;
                check_return(suite, *s, setup_start::handleHallOfFame,
                             [&](State& state, Word target, unsigned n) -> Word {
                    Cpu cpu(state);
                    switch (target) {
                    case 0x1073ef70:
                        return cpu.r(4) == 2 ? 0x4567fffe : same ? (source ? 0xff : 0) : 1;
                    case 0x10743510:
                        require(cpu.r(4) == Word(-2), "Fame scroll panel");
                        return 17;
                    case 0x1073f1e0:
                        if (cpu.r(4) == 1) {
                            require(cpu.r(5) == 17, "Fame remembered row");
                            ++scrolls;
                        } else {
                            require(!cpu.r(4) && cpu.r(5) == (source ? 0x123400ffu : 0u), "Fame selection history");
                            ++changes;
                        }
                        break;
                    case 0x100edf20:
                        ++browsers;
                        require(cpu.r(6) == preferences + 12 && cpu.r(5) == (action == 47) &&
                                cpu.u32(cpu.sp() + 0x3c) == action - 7 && !cpu.u32(cpu.sp() + 0x4c),
                                "Fame browser mode");
                        break;
                    case 0x102a54b0: return same ? 4 : 0;
                    case 0x102a83a0: return Word(-1);
                    }
                    return identityService(state, target, n);
                });
                require(scrolls == 2u * bool(source) && changes == 2u * (std::int16_t(action) == 46 && !same) &&
                        browsers == 2u * (action == 47 || action == 48), "Fame event outcome");
            }
        }
    }
}

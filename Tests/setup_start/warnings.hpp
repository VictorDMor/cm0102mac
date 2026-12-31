// Included in the startup checker's fixture namespace.
void warningScreens() {
    std::mt19937 random(seed);
    for (bool memory : {false, true}) {
        for (Word mode : {0u, 1u, 2u, 3u, 4u, 0x80000102u, 0xffffffffu}) {
            for (Word appended : {0x100u, 0xffu}) {
                auto s = input(memory ? 0x103410b0 : 0x10340d40, random());
                Cpu c(*s);
                c.set(3, mode);
                c.put8(cell(-0x745c), mode);
                unsigned history = 0;
                check_return(suite, *s, memory ? setup_start::openMemoryWarning : setup_start::openDiskWarning,
                             [&](State& state, Word target, unsigned) {
                    Cpu cpu(state);
                    if (target == 0x1073e4b0) {
                        require(cpu.r(4) == cell(memory ? -0x4edc : -0x4ed4) &&
                                cpu.r(5) == cell(memory ? -0x4ee0 : -0x4ed8) &&
                                cpu.r(6) == std::uint8_t(mode), "Setup warning callbacks");
                        return appended;
                    }
                    ++history;
                    require(target == 0x1073f1e0 && !cpu.r(4) && cpu.r(5) == std::uint8_t(mode) && !cpu.r(6),
                            "Setup warning history byte");
                    return 0u;
                });
                require(history == ((appended & 255) ? 2u : 0u), "Setup warning history count");
            }
            auto s = input(memory ? 0x10341120 : 0x10340db0, random());
            Cpu c(*s);
            c.put32(toc - 0x7bc4, cell(-0x7bc4));
            c.put16(cell(-0x7bc4), random());
            unsigned quit = 0, footer = 0, labels = 0, details = 0;
            check_return(suite, *s, memory ? setup_start::buildMemoryWarning : setup_start::buildDiskWarning,
                         [&](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                switch (target) {
                case 0x1073ef70: return mode;
                case 0x10739680:
                    ++details;
                    return 1234;
                case 0x1077b720:
                    require(!memory && cpu.r(3) == cpu.sp() + 0x68 && cpu.r(5) == 1234, "Disk warning detail");
                    break;
                case 0x10727890: {
                    constexpr Word diskLabels[] = {0xcd5, 0xd4c, 0xdc4, 0xe39};
                    constexpr Word memoryLabels[] = {0xed0, 0xf45, 0xfbb, 0x102e};
                    const auto type = std::min(mode & 255, 3u);
                    if (cpu.r(4) == pool + (memory ? memoryLabels[type] : diskLabels[type])) ++labels;
                    break;
                }
                case 0x10744430:
                    require(cpu.u32(cpu.sp() + 0x44) == 61, "Memory warning exit command");
                    ++quit;
                    break;
                case 0x10719740:
                    require(cpu.u32(cpu.sp() + 0x58) == (memory ? 52u : 51u), "Setup warning dismissal");
                    ++footer;
                }
                return identityService(state, target, n);
            });
            const bool exit = memory && ((mode & 255) == 2 || (mode & 255) == 3);
            require(quit == 2u * exit && footer == 2 && labels == 2 && details == 2u * !memory,
                    "Setup warning variant");
        }
    }
}

void warningEvents() {
    std::mt19937 random(seed);
    for (bool memory : {false, true}) {
        for (Word action : {0u, 51u, 52u, 61u, 0xfffeu, 0x10033u, 0x10034u}) {
            for (unsigned source : {0u, 1u, 2u}) {
                for (bool active : {false, true}) {
                    auto s = input(memory ? 0x10341340 : 0x10340f90, random());
                    Cpu c(*s);
                    constexpr Word control = dialog + 0xba86c;
                    const Word event = source == 0 ? 0xbd00ffffu : 0xbd000001u;
                    c.set(3, event);
                    c.put16(manager + 0x25819e, source == 2 ? 0 : action);
                    c.put32(control + 0x17c, source == 2 ? action : 0);
                    const bool quit = memory && action == 61;
                    const bool dismiss = std::uint16_t(action) == (memory ? 52 : 51);
                    const bool stop = quit && source == 0 && active;
                    unsigned checks = 0, exits = 0, menus = 0;
                    check_return(suite, *s, memory ? setup_start::handleMemoryWarning : setup_start::handleDiskWarning,
                                 [&](State& state, Word target, unsigned) -> Word {
                        Cpu cpu(state);
                        switch (target) {
                        case 0x1073ec00:
                            ++checks;
                            require(cpu.r(3) == manager, "Warning history query");
                            return active ? 0xff : 0x100;
                        case 0x1076f7d0:
                            ++exits;
                            require(!cpu.r(3), "Warning exit argument");
                            if (active) {
                                // A returning service changes the active screen.
                                cpu.put16(manager + 0x2c58, 0);
                                cpu.put32(manager + 0x24, dialog + 0x17c);
                                cpu.put32(control + 2 * 0x17c, Word(-2));
                            }
                            return 0;
                        case 0x102a54b0:
                            ++menus;
                            require(cpu.r(3) == event, "Warning menu argument");
                            return active ? 8 : 0;
                        case 0x102a83a0: return source == 2 ? Word(-9) : 0;
                        default: throw std::runtime_error("Unexpected warning service");
                        }
                    }, stop ? 1 : 0);
                    require(checks == 2u * dismiss && exits == 2u * (quit && !stop) &&
                            menus == 2u * (!dismiss && action != 0xfffe && !(quit && active)),
                            "Setup warning command outcome");
                }
            }
        }
    }
}

// Included in the startup checker's fixture namespace.
auto bootInput(Word pc, Word mutation) {
    auto s = input(pc, mutation);
    Cpu c(*s);
    for (int slot : {-0x4e2c, -0x4e30, -0x4e28, -0x4e1c, -0x62b0, -0x7450, -0x7b80, -0x7b74, -0x79ec})
        c.put32(toc + slot, cell(slot));
    for (int slot : {-0x4e1c, -0x62b0, -0x743c, -0x62ac, -0x79ec}) c.put8(cell(slot), 0xff);
    c.put8(cell(-0x745c), 0);
    c.put8(toc - 0x38b8, 1);
    return s;
}
void startOpeners() {
    std::mt19937 random(seed);
    for (Word appended : {0u, 1u, 0x100u, 0xffu}) {
        for (Word flag : {0u, 1u, 0xffu}) {
            auto s = bootInput(0x103344c0, random());
            Cpu c(*s);
            c.put8(preferences + 0x12b, flag);
            unsigned stores = 0;
            check_return(suite, *s, setup_start::openStartScreen, [&](State& state, Word target, unsigned) {
                Cpu cpu(state);
                if (target == 0x1073e350) {
                    require(cpu.r(3) == manager && !cpu.r(4) && cpu.r(5) == cell(-0x4e2c) &&
                            cpu.r(6) == cell(-0x4e30) && !cpu.r(7) && !cpu.r(8) && !cpu.r(9), "Start menu opener");
                    return appended;
                }
                require(target == 0x1073f1e0 && !cpu.r(4) && cpu.r(5) == !flag && !cpu.r(6), "Preferences request");
                ++stores;
                return 0u;
            });
            require(stores == 2u * bool(appended & 255), "Start menu history count");
        }
    }
}

void bootCases() {
    std::mt19937 random(seed);
    constexpr Word trials = fixture + 0xd800, clock = 0x13e6d8;
    enum class Seed { missing, malformed, zero, positive, negative };
    const auto test = [&](Seed mode, unsigned repeats, bool option, bool badFolder, unsigned stop = 0) {
        auto s = bootInput(0x103342b0, random());
        const bool specified = mode != Seed::missing && mode != Seed::malformed;
        const Word parsed = mode == Seed::negative ? Word(-1) : mode == Seed::positive ? 12345 : 0;
        unsigned seeds = 0, titles = 0, cleanups = 0, dates = 0;
        check_return(suite, *s, setup_start::startSetup, [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x107460c0:
                require(cpu.r(3) == pool + 2, "Setup directory key");
                return path;
            case 0x10746300:
                require(cpu.r(3) == path && cpu.r(4) == cpu.sp() + 0x64, "Setup directory");
                return badFolder ? 0x100 : 0xff;
            case 0x10739890:
            case 0x10768810:
            case 0x1077b720:
            case 0x10769b60:
                require(badFolder, "Unexpected setup directory alert");
                return 0;
            case 0x1076f7d0:
                require(cpu.r(3) == Word(-1) && !cpu.u8(cell(-0x7bac)), "Setup directory exit");
                return 0;
            case 0x107158a0:
                ++dates;
                require(cpu.r(3) == cell(-0x7b80) && cpu.r(4) == 1 && !cpu.r(5) && cpu.r(6) == 2001 &&
                        cpu.r(7) == Word(-1), "Initial setup date");
                return 0;
            case 0x10746a30:
                require(cpu.u32(cell(-0x7b74)) == 0xfffc1fba && !cpu.u8(cell(-0x79ec)), "Initial date state");
                return clock;
            case 0x1077dda0:
                require(cpu.r(3) == options, "Startup argument list");
                if (cpu.r(4) == pool + 0x2a) return mode == Seed::missing ? 0 : options + 3;
                require(cpu.r(4) == pool + 0x33 && !cpu.u8(cell(-0x4e1c)), "Startup option lookup");
                return option ? options + 32 : 0;
            case 0x1077dad0:
                require(cpu.r(3) == options + 8 && cpu.r(4) == pool + 0x30 && cpu.r(5) == cpu.sp() + 0x38,
                        "Seed conversion arguments");
                cpu.put32(cpu.r(5), parsed);
                return specified ? 1 : Word(-1);
            case 0x107474a0:
                ++seeds;
                require(cpu.r(3) == parsed && cpu.u32(cell(-0x7450)) == clock, "Initial RNG seed");
                return 0;
            case 0x102d5b30:
                require(cpu.u32(cell(-0x7450)) == (specified ? parsed : clock) &&
                        cpu.u8(toc - 0x38b8) == !option, "Initial seed and option");
                return n;
            case 0x103344c0:
                ++titles;
                for (int slot : {-0x743c, -0x62ac, -0x62b0, -0x63cc, -0x63d0})
                    require(!cpu.u8(cell(slot)), "Stale setup attempt");
                return 0;
            case 0x1073c730: {
                const auto attempt = cpu.u32(trials);
                require(attempt <= repeats && cpu.r(3) == manager, "Unexpected menu iteration");
                cpu.put32(trials, attempt + 1);
                if (attempt < repeats) {
                    cpu.put8(cell(-0x63cc), attempt == 1 ? 0 : 0xff);
                    cpu.put8(cell(-0x63d0), attempt != 0);
                    for (int slot : {-0x743c, -0x62ac, -0x62b0}) cpu.put8(cell(slot), 1);
                }
                return 0;
            }
            case 0x1034dea0:
                ++cleanups;
                require(cpu.r(3) == 1 && (cpu.u8(cell(-0x63cc)) || cpu.u8(cell(-0x63d0))),
                        "Setup cleanup before flag reset");
                return 0;
            case 0x1073e990:
                require(cpu.u8(cell(-0x745c)) == 1 && cpu.r(3) == manager && cpu.r(4) == cell(-0x4e20) &&
                        cpu.r(5) == cell(-0x4e24) && cpu.r(9) == cell(-0x4e28) && cpu.r(10) == 5,
                        "Default manager screen");
                return 0;
            default: throw std::runtime_error("Unexpected setup service " + hex_address(target));
            }
        }, stop);
        if (!stop) require(dates == 2 && seeds == 2 && titles == 2 * (repeats + 1) && cleanups == 2 * repeats,
                           "Menu retry repeated one-time setup");
    };
    for (auto mode : {Seed::missing, Seed::malformed, Seed::zero, Seed::positive, Seed::negative}) {
        test(mode, 0, false, false);
        test(mode, 3, true, false);
    }
    test(Seed::missing, 1, true, true);
    test(Seed::missing, 0, true, true, 7);
    test(Seed::positive, 0, false, false, 11);
}

// Included in the startup checker's fixture namespace.
void nationalityEvents() {
    std::mt19937 random(seed);
    for (Word response : {0u, 1u, 0x100u, 0xffu}) {
        auto s = identityInput(0x1033b2e0, random());
        Cpu c(*s);
        const auto primary = response == 1 ? nations : 0;
        c.put32(cell(-0x64c4), primary);
        check_return(suite, *s, setup_start::openTeamSelection, [=](State& state, Word target, unsigned n) {
            if (target == 0x1073e4b0) return response;
            Cpu cpu(state);
            require(cpu.r(5) == (cpu.r(4) ? 0 : primary), "Team screen must use the primary league");
            return identityService(state, target, n);
        });
    }
    for (int source : {-1, 0, 1}) {
        for (int action : {28, 29, 30, -3, 27, 0, 44}) {
            auto s = identityInput(0x1033b0a0, random());
            Cpu c(*s);
            c.set(3, 0x12340000u | std::uint16_t(source));
            const auto control = dialog + 0xba864 + 0x17c;
            c.put32(control + 8, 0x12340000u | std::uint16_t(action));
            c.put32(control + 0x48, nations + 0x128);
            c.put16(manager + 0x25819e, source == 1 ? 0 : action);
            c.put32(staff + 0xc, nations);
            check_return(suite, *s, setup_start::handleNationalityEvent,
                         [=](State& state, Word target, unsigned n) -> Word {
                             if (target == 0x1073ef70) return 0x12348001;
                             if (target == 0x10743510) return 17;
                             if (target == 0x102a54b0) return action == 44 ? 42 : 0;
                             if (target == 0x102a83a0) return action ? Word(-5) : 0;
                             return identityService(state, target, n);
                         });
        }
    }
}

void nationalityScreens() {
    std::mt19937 random(seed);
    constexpr Word base = fixture + 0x50000, upper = fixture + 0x46000;
    constexpr int slots[] = {-0x7508, -0x7650, -0x7510, -0x7b68, -0x653c, -0x7590, -0x750c, -0x7a10,
                             -0x7594, -0x7a00, -0x7af4, -0x7598, -0x7a28, -0x65c8, -0x75c4, -0x759c,
                             -0x7a14, -0x7a24, -0x7578, -0x7504, -0x75a8, -0x79fc, -0x7574, -0x758c,
                             -0x7a1c, -0x66a4, -0x74e4, -0x7a18, -0x7514, -0x75b0, -0x7a20, -0x757c};
    struct Case {
        int total;
        bool full;
        int selected;
        bool centre;
    };
    constexpr Case cases[] = {{0, false, -1, true},  {-1, true, -1, false},   {1, true, 0, true},
                              {4, false, 2, false},  {35, false, 31, true},   {35, true, 34, true},
                              {35, false, 34, true}, {250, true, 249, false}, {251, true, 0, true},
                              {35, false, 34, true}, {5, true, 3, true},      {4, false, 2, true}};
    for (Word i = 0; i < std::size(cases); ++i) {
        const auto test = cases[i];
        auto s = identityInput(0x1033a780, random());
        Cpu c(*s);
        s->memory.map(base, 0x13000);
        s->memory.map(upper, 0x1000);
        for (int slot : {-0x7bd4, -0x7bcc, -0x4e8c})
            c.put32(toc + slot, cell(slot));
        c.put32(toc - 0x62bc, upper);
        c.put32(toc - 0x4e88, jumpTable);
        c.put32(toc - 0x38a4, random());
        c.put32(jumpTable + 128, Word(-1));
        c.put32(cell(-0x7b98), base);
        c.put32(cell(-0x7b04), test.total);
        c.put32(staff + 0xc, test.selected < 0 ? 0 : base + test.selected * 0x128);
        for (Word j = 0; j < std::size(slots); ++j) {
            c.put32(toc + slots[j], cell(slots[j]));
            c.put32(cell(slots[j]), j);
        }
        for (int j = 0; j < test.total; ++j)
            if (j != 1 || test.total >= 250) c.put32(base + j * 0x128 + 0x74, pool + 8);
        const Word inherited = i == 9 ? 45 : 0;
        c.set(14, inherited);
        c.put8(upper + 0x81, 0xc1);
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073ef70:
                if (cpu.r(4) == 3) return test.full ? 0x1ff : 0x100;
                if (cpu.r(4) == 2) return test.centre;
                return 5;
            case 0x1076d470:
                return i == 1 ? 1 : 14;
            case 0x107198c0:
                return i == 0 ? Word(-1) : 2;
            case 0x10727880:
                return i % 2 ? 7 : 9;
            case 0x1077b720:
                if (cpu.lr() != 0x1033ae20)
                    cpu.put8(cpu.r(3) + 2, n % 2 ? 0xff : 0x81);
                else
                    require(cpu.r(8) == 0xd06, "Nationality overflow assertion");
                return 8;
            case 0x10768300: {
                const auto size = cpu.r(4);
                if (test.total >= 250) require(size == 250, "Nationality cap");
                if (test.total == 35) require(size == (test.full ? 34u : 31u), "Nationality filter");
                const auto first = cpu.r(3), last = first + 4 * (size - 1);
                const auto value = cpu.u32(first);
                cpu.put32(first, cpu.u32(last));
                cpu.put32(last, value);
                return 0;
            }
            case 0x1073f1e0:
                if (cpu.r(4) == 0 && (i == 6 || i == 9))
                    require(cpu.r(5) == inherited - 12, "Unmatched nationality scroll");
                break;
            case 0x1073eb00:
                return i % 2;
            }
            return identityService(state, target, n);
        };
        check_return(suite, *s, setup_start::buildNationality, service, i == 11 ? 18 : 0);
    }
}

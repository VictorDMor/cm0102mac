// Included in the startup checker's fixture namespace.
void restoreManagerCases() {
    std::mt19937 random(seed);
    for (Word mode = 0; mode < 12; ++mode) {
        auto s = managerInput(0x10354eb0, random());
        Cpu c(*s);
        for (int key : {-0x63d4, -0x63d8}) c.put32(toc + key, cell(key));
        const auto total = mode == 0 ? 0u : mode == 10 ? 16u : mode == 9 ? 3u : mode == 2 ? 2u : 1u;
        for (Word i = 0; i < total; ++i) c.put8(managerSlot(i) + 0x6b, 1);
        if (mode != 3) c.put32(activeStaff, 0);
        c.put8(cell(-0x62b0), mode == 4 || mode == 5 ? 0xff : 0);
        if (mode == 6) c.put32(humanTable + 8, 1);
        check_return(suite, *s, setup_start::restoreManagers, [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x10148eb0:
                require(cpu.r(3) == humanTable, "Restore human table");
                cpu.put8(secret, mode == 7 || mode == 8 || (mode == 9 && cpu.r(4) != managerSlot(0)) ? 'x' : 0);
                return secret;
            case 0x10147e70:
                require(cpu.r(4) && (cpu.u8(secret) || cpu.u8(cell(-0x62b0))), "Unexpected away query");
                return mode == 5 || mode == 8 ? 0xff : 0x100;
            case 0x101492d0:
                require(cpu.r(4) == 1 && cpu.r(5) >= managerSlot(15) && cpu.r(5) <= managerSlot(0), "Restore holiday");
                cpu.put32(humanTable + 8, cpu.u32(humanTable + 8) + 1);
                return 0;
            case 0x1073f860:
                require(cpu.r(4) == cell(-0x63d4) && cpu.r(5) == cell(-0x63d8) && cpu.r(6), "Queue manager");
                if (mode == 10) cpu.put16(manager + 0x2c58, 0);
                break;
            }
            return identityService(state, target, n);
        }, mode == 11 ? 2 : 0);
    }
}

void managerGroupOpenCases() {
    std::mt19937 random(seed);
    enum Flow { holiday, away, career, initial, multiple, loaded, reserve };
    for (Flow flow : {holiday, away, career, initial, multiple, loaded, reserve}) {
        for (Word append : {0x100u, 0xffu}) {
            auto s = managerInput(0x103551f0, random());
            Cpu c(*s);
            // The callback's argument and the current group's index can differ.
            c.set(3, 0x43210002);
            c.put32(humanTable + 8, flow == holiday ? 1 : Word(-1));
            c.put32(humanTable + 12, flow == away ? 1 : 0);
            c.put8(cell(-0x745c), flow == career);
            c.put16(manager + 0x2c0, flow == initial ? 0 : 2);
            c.put16(manager + 0x2c38 + 4, flow == multiple ? 2 : 1);
            c.put8(cell(-0x62ac), flow == loaded ? 0xff : 0);
            unsigned lists = 0, identities = 0, fields = 0;
            check_return(suite, *s, setup_start::managerGroupOpened, [&](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                if (target == 0x1073e4b0) {
                    require(cpu.r(4) == cell(-0x4e20) && cpu.r(5) == cell(-0x4e24), "Manager list callbacks");
                    ++lists;
                    return append;
                }
                if (target == 0x1073f1e0) {
                    require(cpu.r(4) < 5 && !cpu.r(5) && !cpu.r(6), "Manager list initial field");
                    ++fields;
                }
                if (target == 0x10339920) ++identities;
                if (target == 0x1001d410) require(flow == career && !cpu.r(3) && !cpu.r(7), "Group club screen");
                return identityService(state, target, n);
            });
            const bool list = flow == holiday || flow == away || flow == loaded || flow == reserve;
            require(lists == 2u * list && identities == 2u * (!list || flow == reserve) &&
                        fields == 5u * lists * bool(append & 255), "Group opening path");
        }
    }
}

void managerGroupCloseCases() {
    std::mt19937 random(seed);
    for (int type : {-1, 0, 1, 5, 0xff}) {
        auto s = managerInput(0x103557e0, random());
        Cpu c(*s);
        c.put32(activeStaff, type < 0 ? 0 : staff);
        c.put8(staff + 0x6b, type);
        check_return(suite, *s, setup_start::editingManager, {});
        for (Word mode : {0u, 1u, 2u}) {
            auto closing = managerInput(0x10355450, random());
            Cpu cpu(*closing);
            cpu.put32(activeStaff, type < 0 ? 0 : staff);
            cpu.put8(staff + 0x6b, type);
            if (!mode) cpu.put32(cell(-0x7a54), 0);
            check_return(suite, *closing, setup_start::managerGroupClosed, [=](State& state, Word target, unsigned n) {
                Cpu after(state);
                if (target == 0x10147e70) {
                    require(!after.r(4), "Current manager lookup");
                    return mode == 2 ? 0xffu : 0x100u;
                }
                if (target == 0x10147fd0) require(mode == 1 && after.r(4) == 1 && !after.r(5), "Set current away");
                if (target == 0x101cea10)
                    require(after.u8(staff + 0x6b) == (type == 5 ? 0 : std::uint8_t(type)), "Reservation release");
                return identityService(state, target, n);
            });
        }
    }
}

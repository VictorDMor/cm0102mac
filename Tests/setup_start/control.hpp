// Included in the startup checker's fixture namespace.
auto controlInput(Word entry, Word mutation) {
    auto s = confirmationInput(entry, mutation);
    Cpu c(*s);
    for (int slot : {-0x4ea4, -0x4ea8, -0x4eac, -0x4eb0, -0x63d8, -0x63d4})
        c.put32(toc + slot, cell(slot));
    c.put16(toc - 0x389c, mutation);
    c.put16(toc - 0x3898, mutation >> 16);
    c.put8(otherClub + 0x242, mutation >> 16);
    c.put8(otherClub + 0x23b, mutation >> 24);
    c.set(3, staff);
    return s;
}
void controlScreens() {
    std::mt19937 random(seed);
    for (bool entry : {false, true}) {
        for (Word result : {0u, 1u, 0x100u, 0xffu}) {
            auto s = controlInput(entry ? 0x1033c2a0 : 0x1033c900, random());
            check_return(suite, *s, entry ? setup_start::openManagerPassword : setup_start::openResumeControl,
                         [=](State& state, Word target, unsigned n) {
                Cpu c(state);
                if (target == 0x1073e4b0) return result;
                if (target == 0x1073f1e0) require(!c.r(4) && c.r(5) == staff, "Manager history key");
                if (target == 0x10149010) require(entry && c.r(4) == staff, "Password input record");
                return identityService(state, target, n);
            });
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        auto s = controlInput(0x1033c330, random());
        Cpu c(*s);
        if (i == 0) c.put8(repeat, 0);
        if (i == 1) storeText(c, repeat, std::string(49, 'x'));
        check_return(suite, *s, setup_start::buildManagerPassword, [=](State& state, Word target, unsigned n) {
            Cpu cpu(state);
            if (target == 0x1073ef70) return staff;
            if (target == 0x10719740)
                require(cpu.u32(cpu.sp() + 0x50) == repeat && cpu.u32(cpu.sp() + 0x54) == 50, "Password editor");
            if (target == 0x107444e0 && !cpu.r(5) && i == 2) cpu.put8(repeat, 0);
            return identityService(state, target, n);
        }, i == 3 ? 13 : 0);
    }
    for (unsigned jobs = 0; jobs < 4; ++jobs) {
        auto s = controlInput(0x1033c970, random());
        Cpu c(*s);
        c.put32(staff + 0x20, jobs & 1 ? otherClub : 0);
        c.put32(staff + 0x24, jobs & 2 ? selectedClub : 0);
        check_return(suite, *s, setup_start::buildResumeControl, [=](State& state, Word target, unsigned n) {
            if (target == 0x1073ef70) return staff;
            if (target == 0x10713050) require(Cpu(state).r(3) == (jobs & 1 ? otherClub : selectedClub), "Background");
            return identityService(state, target, n);
        });
    }
}

void controlEvents() {
    enum Flow { dismissal, edit, cancel, alreadyActive, wrong, accept, switchGroup, menu, fallback, ignore };
    std::mt19937 random(seed);
    for (bool entry : {false, true}) {
        for (Flow flow : {dismissal, edit, cancel, alreadyActive, wrong, accept, switchGroup, menu, fallback, ignore}) {
            if (!entry && (flow == edit || flow == wrong)) continue;
            for (int index : {-1, 0, 1}) {
                auto s = controlInput(entry ? 0x1033c5b0 : 0x1033cc20, random());
                Cpu c(*s);
                const Word yes = entry ? 36 : 38;
                const Word action = flow == edit ? 34 : flow == cancel ? yes - 1 : flow >= menu ? 0xfffd : yes;
                c.set(3, 0x23450000u | std::uint16_t(index));
                c.put8(manager + 0x2c5f, flow == dismissal || flow == cancel);
                c.put32(manager + 0x2581a0, flow == dismissal ? 59 : 1);
                c.put16(manager + 0x25819e, index == 1 ? 0 : action);
                if (index == 1) c.put32(dialog + 0xba86c + 0x17c, 0xabcd0000u | action);
                c.put32(activeStaff, flow == switchGroup ? staff + 0x300 : 0);
                storeText(c, pool + 0x7b4, "fixture");
                if (flow == wrong) storeText(c, repeat, "different");
                if (flow == accept && index == 0) storeText(c, repeat, "fixture");
                check_return(suite, *s, entry ? setup_start::handleManagerPassword : setup_start::handleResumeControl,
                             [=](State& state, Word target, unsigned n) -> Word {
                    Cpu cpu(state);
                    switch (target) {
                    case 0x1073ef70: return staff;
                    case 0x1073ffe0:
                        require(cpu.r(4) == staff, "Manager group lookup");
                        return flow == alreadyActive ? 0x10000u : index ? Word(-1) : 0xaaaafffeu;
                    case 0x100f05a0:
                        require(cpu.r(9) == (flow == alreadyActive ? 59u : 0u), "Control warning action");
                        if (flow == wrong) require(!cpu.u8(repeat) && cpu.u8(secret), "Incorrect input not cleared");
                        break;
                    case 0x101492d0:
                    case 0x10147fd0:
                        require((flow == accept || flow == switchGroup) && cpu.r(5) == staff && !cpu.r(4),
                                "Manager availability");
                        if (target == 0x10147fd0 && flow == accept && index == 1) cpu.put16(manager + 0x2c58, 0);
                        break;
                    case 0x1073f860:
                        require(flow == switchGroup && cpu.r(6) == staff, "Configure active screen");
                        break;
                    case 0x102a54b0: return flow == menu ? Word(-4) : 0;
                    case 0x102a83a0: return flow == fallback ? Word(-2) : 0;
                    }
                    return identityService(state, target, n);
                });
            }
        }
    }
}

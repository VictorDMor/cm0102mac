// Included in the startup checker's fixture namespace.
constexpr Word selectedClub = fixture + 0x50000, job = selectedClub + 0x400, relatedClub = selectedClub + 0x500,
               otherClub = selectedClub + 0x800, managerList = selectedClub + 0xb00, factors = selectedClub + 0xe00;

auto confirmationInput(Word entry, Word mutation) {
    auto s = identityInput(entry, mutation);
    Cpu c(*s);
    s->memory.map(selectedClub, 0x1000);
    for (int slot : {-0x4e9c, -0x4ea0, -0x7420, -0x7978, -0x79f0, -0x7b54})
        c.put32(toc + slot, cell(slot));
    c.put16(toc - 0x38a0, mutation);
    c.put8(selectedClub + 0x242, mutation);
    c.put8(selectedClub + 0x23b, mutation >> 8);
    c.put32(selectedClub, 1);
    c.put32(selectedClub + 0x2c, nations);
    c.put32(staff + 0x1c, job);
    c.put32(toc - 0x4ee4, factors);
    c.put_f64(factors, 750.);
    c.put_f64(factors + 8, 2.5);
    c.put64(factors + 16, 0x4330000080000000ull);
    c.put32(cell(-0x79f0), managerList);
    c.put32(managerList, managerList + 0x40);
    c.put8(managerList + 0x40 + 0x4c + 2, 0xed);
    return s;
}

void confirmationScreens() {
    std::mt19937 random(seed);
    for (Word answer : {0u, 1u, 0x100u, 0xffu}) {
        auto s = confirmationInput(0x1033bd50, random());
        Cpu(*s).set(3, selectedClub);
        check_return(suite, *s, setup_start::openClubConfirmation, [=](State& state, Word target, unsigned n) {
            Cpu c(state);
            if (target == 0x1073e4b0) return answer;
            require(target == 0x1073f1e0 && !c.r(4) && c.r(5) == selectedClub, "Confirmation history");
            return identityService(state, target, n);
        });
    }
    for (unsigned i = 0; i < 3; ++i) {
        auto s = confirmationInput(0x1033bdc0, random());
        check_return(suite, *s, setup_start::buildClubConfirmation, [=](State& state, Word target, unsigned n) {
            Cpu c(state);
            if (target == 0x1073ef70) return selectedClub;
            if (target == 0x107198c0) return i ? Word(-1) : 7u;
            if (target == 0x107444e0)
                require(c.u32(c.sp() + 0x40) == 32 + c.r(5), "No / Yes order");
            return identityService(state, target, n);
        }, i == 2 ? 15 : 0);
    }
}

void confirmationEvents() {
    std::mt19937 random(seed);
    enum Flow { dismiss, reject, occupied, scheduled, hire, fog, menu, fallback, ignore };
    struct Case {
        Flow flow;
        int index;
    };
    constexpr Case cases[] = {{dismiss, -1}, {reject, 0}, {reject, -1}, {occupied, 1}, {scheduled, 0},
                              {hire, -1}, {fog, 1}, {menu, 1}, {fallback, -1}, {ignore, 0}};
    for (auto [flow, index] : cases) {
        auto s = confirmationInput(0x1033bfd0, random());
        Cpu c(*s);
        const Word action = flow == reject ? 32 : flow <= fog ? 33 : 40;
        c.set(3, 0xabcd0000u | std::uint16_t(index));
        c.put8(manager + 0x2c5f, flow == dismiss || flow == reject);
        c.put32(manager + 0x2581a0, flow == dismiss ? 59 : 1);
        c.put16(manager + 0x25819e, index == 1 ? 0 : action);
        if (index == 1) c.put32(dialog + 0xba86c + 0x17c, 0x43210000u | action);
        c.put32(selectedClub + 0x90, staff + 0x300);
        c.put32(cell(-0x7420), flow == hire ? 0 : managerList);
        c.put8(cell(-0x797c), flow == fog);
        c.put32(cell(-0x7978), otherClub);
        check_return(suite, *s, setup_start::confirmClub, [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073ef70: return selectedClub;
            case 0x1014c2e0: return flow == occupied ? 0xff : 0x100;
            case 0x101cd250: return flow == scheduled;
            case 0x100f05a0:
                require(cpu.r(9) == (flow == occupied ? 59u : 0u), "Warning continuation");
                break;
            case 0x103414d0:
                require(cpu.u8(staff + 0x6b) == 1 && cpu.r(3) == staff && cpu.r(4) == selectedClub, "Hire inputs");
                cpu.put32(staff + 0x24, selectedClub);
                return 1;
            case 0x106fda80:
                require(cpu.r(3) == otherClub && cpu.r(4) == staff && cpu.u32(staff + 0x24) == selectedClub,
                        "Knowledge update before appointment");
                break;
            case 0x102a54b0: return flow == menu ? Word(-4) : 0;
            case 0x102a83a0: return flow == fallback ? Word(-2) : 0;
            }
            return identityService(state, target, n);
        });
    }
}

void appointments() {
    std::mt19937 random(seed);
    enum Incumbent { direct, none, vacant, related };
    enum Extra { ordinary, exempt, empty, human, replace };
    struct Case {
        int rating;
        Incumbent incumbent;
        Extra extra;
        bool tracked;
    };
    constexpr Case cases[] = {{6000, direct, ordinary, false}, {0, none, exempt, true}, {1, vacant, empty, false},
                              {9999, related, human, true}, {10000, direct, replace, false}, {-19, none, ordinary, true},
                              {-32768, related, replace, false}, {32767, direct, ordinary, true}};
    for (auto [rating, incumbent, extra, tracked] : cases) {
        auto s = confirmationInput(0x103414d0, random());
        Cpu c(*s);
        c.set({{3, staff}, {4, selectedClub}});
        c.put16(selectedClub + 0x1ec, rating);
        c.put32(selectedClub + 0x90, incumbent == direct ? staff + 0x300 : 0);
        c.put32(relatedClub + 0x90, incumbent == related ? staff + 0x300 : 0);
        c.put32(otherClub + 0x90, extra == empty ? 0 : staff + 0x380);
        c.put8(cell(-0x745c), tracked);
        check_return(suite, *s, setup_start::appointManager, [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x100ce320: return incumbent == none ? 0 : relatedClub;
            case 0x100c7d00: return extra != ordinary;
            case 0x100ce250: return extra == exempt;
            case 0x100c7860: return otherClub;
            case 0x1014c2e0: return extra == human;
            case 0x101aa680:
                require(cpu.u32(cpu.r(4) + 0x90) && (cpu.r(4) != otherClub || extra == replace), "Dismissal");
                cpu.put32(cpu.r(4) + 0x90, 0);
                break;
            case 0x10494ab0:
                require(cpu.i16(job + 0x28) == 3000 + rating / 10 && cpu.i16(job + 0x2a) == 3000 + rating / 10 &&
                        cpu.i16(job + 0x2c) == int(750 + rating / 2.5) && cpu.u8(staff + 0x65) == 20,
                        "Initial manager reputation");
                break;
            case 0x101b0100:
                require(cpu.r(3) == managerList && cpu.r(4) == selectedClub && cpu.r(5) == staff, "Appointment");
                cpu.put32(selectedClub + 0x90, staff);
                cpu.put32(staff + 0x24, selectedClub);
                break;
            }
            return identityService(state, target, n);
        });
    }
    for (bool noStaff : {false, true}) {
        auto s = confirmationInput(0x103414d0, random());
        Cpu(*s).set({{3, noStaff ? 0 : staff}, {4, noStaff ? selectedClub : 0}});
        check_return(suite, *s, setup_start::appointManager, identityService);
    }
}

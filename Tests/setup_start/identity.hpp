// Included in the startup checker's fixture namespace.
constexpr Word staff = fixture + 0x43000, secret = staff + 0x200, repeat = staff + 0x240,
               activeStaff = manager + 0x2c0 + 4;
auto identityInput(Word entry, Word mutation) {
    auto s = leagueInput(entry, mutation);
    Cpu c(*s);
    for (int slot : {-0x7a54, -0x7bdc, -0x4e74, -0x4e78, -0x4e80, -0x4e84})
        c.put32(toc + slot, cell(slot));
    c.put32(cell(-0x7a54), staff + 0x300);
    c.put32(manager + 0x2c0 + 4, staff);
    for (Word i = 0; i < 3; ++i) {
        c.put32(staff + 0x28 + 4 * i, staff + 0x100 + i * 32);
        storeText(c, staff + 0x100 + i * 32, "name");
    }
    c.put8(staff + 0x6b, 5);
    storeText(c, secret, "abc");
    storeText(c, repeat, "abc");
    return s;
}
Word identityService(State& state, Word target, unsigned n) {
    Cpu c(state);
    switch (target) {
    case 0x10148eb0:
        return secret;
    case 0x10149010:
        return repeat;
    case 0x1077dbd0:
        return readText(c, c.r(3)).size();
    case 0x1077dc90:
        return Word(readText(c, c.r(3)).compare(readText(c, c.r(4))));
    case 0x103554f0:
        return staff;
    case 0x10727890:
        return c.r(3);
    default:
        return n + 0x12345600;
    }
}
void identityScreens() {
    std::mt19937 random(seed);
    for (Word result : {0u, 1u, 0x100u, 0xffu}) {
        auto s = identityInput(0x1033a6e0, random());
        check_return(suite, *s, setup_start::openNationality, [=](State& state, Word target, unsigned n) {
            return target == 0x1073e4b0 ? result : identityService(state, target, n);
        });
    }
    for (Word i = 0; i < 19; ++i) {
        auto s = identityInput(0x10339920, random());
        Cpu c(*s);
        if (i != 11) c.put32(activeStaff, 0);
        c.put32(toc - 0x4e7c, jumpTable);
        constexpr int ids[] = {-0x7a10, -0x7a20, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                               -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
        for (Word j = 0; j < 11; ++j) {
            c.put32(toc + ids[j], cell(ids[j]));
            c.put32(cell(ids[j]), j + 2);
            c.put32(jumpTable + j * 4, j ? 0x103399e4 + (j - 1) * 28 : 0x103399cc);
        }
        if (i == 14) c.put32(jumpTable, 0x10339ae0);
        if (i == 15) c.put32(jumpTable, 0x10339afc);
        if (i == 16) c.put32(jumpTable, 0x10339b6c);
        // A redirected interior branch consumes the equality flag from language 10.
        if (i == 18) c.put32(jumpTable + 40, 0x10339b54);
        check_return(
            suite, *s, setup_start::openIdentity,
            [=](State& state, Word target, unsigned n) -> Word {
                if (target == 0x10727880) return i == 18 ? 10 : i == 13 ? 0xff : i >= 14 ? 0 : 0xffffff00u | i;
                if (target == 0x1073e4b0) return i % 2;
                return identityService(state, target, n);
            },
            i == 17 ? 3 : 0);
    }
    for (Word i = 0; i < 11; ++i) {
        auto s = identityInput(0x10339b80, random());
        Cpu c(*s);
        c.put32(toc - 0x38ac, random());
        c.put16(toc - 0x38a8, random());
        if (!(i & 1)) c.put8(secret, 0);
        check_return(
            suite, *s, setup_start::buildIdentity,
            [=](State& state, Word target, unsigned n) {
                if (target == 0x1073ef70) return i >= 8 ? 0x80u : i / 2;
                if (i == 9 && target == 0x107445a0 && Cpu(state).lr() == 0x1033a0d4) Cpu(state).put8(secret, 0);
                return identityService(state, target, n);
            },
            i == 10 ? 30 : 0);
    }
}
void identityEvents() {
    std::mt19937 random(seed);
    for (int source : {-1, 0, 1}) {
        for (unsigned i = 0; i < 12; ++i) {
            auto s = identityInput(0x1033a2d0, random());
            Cpu c(*s);
            const Word action = i < 2 ? 26 : i < 4 ? 27 : i < 10 ? Word(-3) : 44;
            c.set(3, 0xabcd0000u | std::uint16_t(source));
            c.put32(dialog + 0xba86c + 0x17c, 0x11110000u | std::uint16_t(action));
            c.put16(manager + 0x25819e, source == 1 ? 0 : action);
            c.put16(manager + 0x2c3a, i == 3 ? 2 : 1);
            if (i == 4 || i == 5) c.put8(staff + 0x100, 0);
            if (i == 4 || i == 6) c.put8(staff + 0x120, 0);
            if (i == 0 || i == 7) c.put8(secret, 0);
            if (i == 8) c.put8(repeat, 'z');
            check_return(suite, *s, setup_start::handleIdentityEvent,
                         [=](State& state, Word target, unsigned n) -> Word {
                             if (target == 0x102a54b0) return i == 10 ? 0 : 42;
                             if (target == 0x102a83a0) return source ? Word(-5) : 0;
                             if (target == 0x100f05a0 && i == 8) {
                                 Cpu cpu(state);
                                 require(!cpu.u8(secret) && !cpu.u8(repeat), "Mismatch retained password text");
                             }
                             return identityService(state, target, n);
                         });
        }
    }
}

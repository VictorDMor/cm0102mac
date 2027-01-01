constexpr Word replacement = fixture + 0x3000, results = fixture + 0xb000, line = results + 0x194;
auto player(Word id) {
    auto s = populated(0x10443f70);
    Cpu c(*s);
    c.set(4, line);
    c.put32(line, id);
    c.put8(line + 0x35, 8);
    return s;
}

void credit() {
    for (int n : {0, 1, 2, 127, 255}) for (int grade : {0, 1, 10, 255}) {
        auto s = player(2);
        Cpu c(*s);
        c.put8(rows + 24 + 10, n);
        c.put16(rows + 24 + 8, 32766);
        c.put16(staff + 0x70 * 2 + 0x5c, 29);
        c.put32(staff + 0x70 * 2 + 0x24, 0);
        c.put8(line + 0x35, grade);
        auto after = suite.compare(*s, owner::creditPlayer, {.repeat_unobserved = true});
        Cpu a(*after);
        require(a.r(3) == Word(n) && a.u8(rows + 34) == std::uint8_t(n + 1) &&
                    a.u16(rows + 32) == std::uint16_t(32766 + grade) && a.u32(rows + 28) == 11 &&
                    a.u8(rows + 35) == 21 && a.u32(table + 4) == 3, "Existing row retains division and age");
    }
    for (int mode = 0; mode < 3; ++mode) for (int club = 0; club < 3; ++club) for (bool ok : {false, true}) {
        if (mode == 2 && !ok) continue;
        auto s = player(4);
        Cpu c(*s);
        const Word n = mode == 0 ? 0 : 3;
        const Word person = staff + 4 * 0x70;
        c.put32(table, n ? rows : 0);
        c.put32(table + 4, n);
        c.put32(table + 8, mode == 2 ? 4 : n);
        c.put16(person + 0x5c, 0x1f2);
        if (club == 0) c.put32(person + 0x24, 0);
        if (club == 1) c.put32(clubs + 4 * 0x248 + 0x30, 0);
        const Reply resize = [=](State& state, Word target, unsigned i) -> Word {
            Cpu a(state);
            if (i == 1) {
                require(mode != 2 && target == (n ? 0x107751b0u : 0x10775130u), "Growth service");
                require(a.r(n ? 4 : 3) == (n + 300) * 12 && (!n || a.r(3) == rows), "Monthly growth size");
                if (ok && n) state.memory.copy_in(replacement, state.memory.copy_out(rows, n * 12));
                return ok ? replacement : 0;
            }
            require(!ok, "Unnecessary growth failure alert");
            if (target == 0x1077b720) require(a.r(8) == 277, "Monthly allocation line");
            if (target == 0x10769b60) a.put32(toc - 0x7bac, running + 1);
            return 1;
        };
        auto after = suite.compare(*s, owner::creditPlayer, {.reply = resize, .repeat_unobserved = true});
        Cpu a(*after);
        require(a.u32(table + 8) == (mode == 2 ? 4 : n + 300) && a.u32(table + 4) == n + ok, "Monthly capacity");
        if (ok) {
            const Word newRow = (mode == 2 ? rows : replacement) + n * 12;
            require(a.u32(newRow) == 4 && a.u32(newRow + 4) == (club == 2 ? 11u : Word(-1)) &&
                        a.u16(newRow + 8) == 8 && a.u8(newRow + 10) == 1 && a.u8(newRow + 11) == 0xf2,
                    "New monthly row");
        } else {
            require(!a.u32(table) && a.u8(running) && !a.u8(running + 1), "Failed growth reloads running cell");
            if (club == 2) for (unsigned stop = 1; stop <= 5; ++stop)
                suite.compare(*s, owner::creditPlayer, {.reply = resize, .stop_at = stop});
        }
    }
}

void matches() {
    for (int minute : {-128, -1, 0, 1, 45, 90, 120}) for (int position : {-5, -4, -1, 0, 10}) {
        auto s = populated(0x10443e20);
        Cpu c(*s);
        c.set(5, results);
        for (Word side : {0, 0x664}) for (Word i = 0; i < 20; ++i) {
            const Word at = line + side + i * 0x4c;
            c.put32(at, i == 0 ? 15 : 2);
            c.put8(at + 0x1d, position);
            c.put8(at + 0x32, minute);
        }
        c.put32(staff + 15 * 0x70, 16);
        const Reply service = [](State& state, Word target, unsigned) -> Word {
            Cpu a(state);
            require(target == 0x10443f70 && a.r(3) == table && a.u32(a.r(4)) == 2, "Monthly record arguments");
            a.put8(a.r(4) + 0x37, 1);
            return 13;
        };
        auto after = suite.compare(*s, owner::recordMatch, {.reply = service, .repeat_unobserved = true});
        for (Word side : {0, 0x664}) for (Word i = 0; i < 20; ++i)
            require(Cpu(*after).u8(line + side + i * 0x4c + 0x37) ==
                    (i && position != -5 && (i < 11 || minute != -1)), "Appearance by side, slot and entrance");
        if (minute == 1 && !position)
            for (unsigned stop : {1u, 11u, 20u, 38u})
                suite.compare(*s, owner::recordMatch, {.reply = service, .stop_at = stop});
    }
    auto s = populated(0x10443e20);
    Cpu c(*s);
    c.set(5, results);
    c.put32(staffSlot, 0);
    const Reply missing = [](State& s, Word target, unsigned) -> Word {
        require(target == 0x10443f70 && Cpu(s).u32(Cpu(s).r(4)) == 0, "Null staff address");
        return 0;
    };
    suite.compare(*s, owner::recordMatch, {.reply = missing, .repeat_unobserved = true});
}

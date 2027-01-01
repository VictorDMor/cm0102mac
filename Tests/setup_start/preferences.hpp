// The same controlled services run from the generated and native roots.
void preferenceOpeningCases() {
    std::mt19937 random(seed);
    constexpr Word edit = fixture + 0x7000, moved = fixture + 0x7800;
    for (const auto pc : {0x1033ce70u, 0x1033cf20u})
        for (Word state : {0u, 1u, 2u, 3u, 0x100u, 0x135700ffu})
            for (Word success : {0u, 1u, 0xffu, 0x100u})
                for (const bool allocated : {false, true}) {
                    const bool inGame = pc == 0x1033cf20;
                    const Word mode = inGame ? ((state & 255) ? 3 : 2) : state & 255;
                    auto source = input(pc, random());
                    Cpu c(*source);
                    c.set(3, state);
                    c.put32(toc - 0x4eb4, dialog);
                    c.put32(toc - 0x4eb8, path);
                    const Reply service = [=](State& s, Word target, unsigned) -> Word {
                        Cpu a(s);
                        switch (target) {
                        case 0x1073e4b0:
                            require(a.r(3) == manager && a.r(4) == dialog && a.r(5) == path, "Preference open");
                            return success;
                        case 0x10773520:
                            require(a.r(3) == 0x150, "Editable preference size");
                            a.put32(cell(-0x7ac8), edit + 0x300);
                            a.put32(toc - 0x7ac8, moved);
                            a.put32(moved, edit + 0x600);
                            return allocated ? edit : 0;
                        case 0x1013f410:
                            require(allocated && a.r(3) == edit && a.r(4) == edit + (inGame ? 0x300 : 0x600),
                                    "Preference cell and primary object lifetimes");
                            return 0x22222222;
                        case 0x1073f1e0:
                            require(a.r(3) == manager && a.r(4) < 2 && a.r(6) == 0 &&
                                    a.r(5) == (a.r(4) ? mode : allocated ? edit : 0), "Preference session data");
                            return 0x51510000 + a.r(4);
                        default: throw std::runtime_error("Unexpected preferences opener service");
                        }
                    };
                    const auto body = inGame ? setup_start::reopenPreferences : setup_start::openPreferences;
                    check_return(suite, *source, body, service);
                    if (allocated && state <= 1 && success == 1)
                        for (unsigned n = 1; n <= 5; ++n) check_return(suite, *source, body, service, n);
                }
    for (Word i = 0; i < 8; ++i) {
        auto source = input(0x103563e0, random());
        Cpu c(*source);
        c.put32(toc - 0x7a9c, edit);
        c.put32(toc - 0x63c8, moved);
        const Reply date = [=](State& s, Word target, unsigned n) -> Word {
            Cpu a(s);
            require(target == 0x10715880 && a.r(3) == (n == 1 || i == 1 ? edit : moved + 8), "Date pair order");
            a.put32(a.r(3), i);
            if (n == 1) a.put32(toc - 0x63c8, i == 1 ? edit : moved + 8);
            return a.r(3);
        };
        check_return(suite, *source, setup_start::initializeSeasonDates, date);
        if (i <= 1) check_return(suite, *source, setup_start::initializeSeasonDates, date, i + 1);
    }
}

void preferenceEventCases() {
    std::mt19937 random(seed);
    constexpr Word edit = fixture + 0x7000, alternate = dialog + 0x1000;
    for (int row : {-2, -1, 0, 1})
        for (Word event : {0u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 61u, 99u})
            for (Word mode : {0u, 1u, 2u, 0x100u, 0xffu})
                for (bool fallback : {false, true}) {
                    auto source = input(0x1033f840, random());
                    Cpu c(*source);
                    const Word value = random();
                    const auto offset = 0xba86c + Word(row) * 0x17c;
                    const bool countries = row != 1;
                    c.set(3, 0x12340000 | std::uint16_t(row));
                    c.put32(toc - 0x7b98, cell(-0x7b98));
                    c.put32(cell(-0x7b98), countries ? preferences : 0);
                    c.put16(manager + 0x25819e, fallback || row == -1 ? event : 77);
                    c.put32(dialog + offset, 0xddcc0000 | (fallback ? 0 : event));
                    c.put32(dialog + offset + 0x40, value);
                    c.put32(manager + 0x24, alternate);
                    c.put32(alternate + offset + 0x40, 0xffff8001);
                    const Reply service = [=](State& s, Word target, unsigned n) -> Word {
                        Cpu a(s);
                        if (target == 0x1073ef70) return a.r(4) ? mode : edit;
                        if (target == 0x1013feb0) require(a.r(3) == (event == 40 ? preferences : edit), "Apply copy");
                        if (target == 0x1013f4d0) require(a.r(3) == edit && a.r(4) == 1, "Destroy copy");
                        if (target == 0x10343200) require((mode & 255) <= 1 && countries, "Resort countries");
                        if (target == 0x1013f680 && event == 45) {
                            require(a.r(4) == 0x2000, "Custom autosave");
                            a.put16(manager + 0x2c58, 0);
                            a.put32(toc - 0x7bb0, 0);
                        }
                        if (target == 0x1013fe00)
                            require(a.r(4) == (row == -1 ? 0u : 0xffff8001u), "Reload signed interval from new pane");
                        return fallback ? 0 : n;
                    };
                    check_return(suite, *source, setup_start::editPreferences, service);
                    if (row == 0 && mode == 0 && event == 45 && !fallback)
                        for (unsigned n = 1; n <= 4; ++n)
                            check_return(suite, *source, setup_start::editPreferences, service, n);
                }
}

void preferenceScreenCases() {
    std::mt19937 random(seed);
    constexpr Word intervals[] = {7, 14, 30, 90, 180, 360, 365};
    constexpr int fonts[] = {-1, 0, 1, 19, 20, 21};
    constexpr Word languages[] = {0, 1, 2, 11};
    for (Word i = 0; i < 32; ++i) {
        auto source = input(0x1033d030, random());
        Cpu c(*source);
        for (int slot : {-0x7bd4, -0x7bcc, -0x7bd0, -0x7bc4, -0x4ebc, -0x4ec0, -0x4ec4, -0x7b10, -0x62c0, -0x7b98})
            c.put32(toc + slot, cell(slot));
        const Word mode = i / 8;
        const Word flags = i % 8 == 7 ? (mode ? 0 : ~Word{}) : 0x2000 | ((i & 1) ? 0x40000000 : 0);
        c.put8(toc - 0x3892, i & 1);
        c.put32(cell(-0x7b98), (i & 1) ? dialog : 0);
        c.put32(preferences + 4, flags);
        c.put8(preferences + 8, i % 11);
        c.put8(preferences + 9, i % 25);
        c.put16(preferences + 10, intervals[i % 7]);
        const Reply service = [=](State& s, Word target, unsigned n) -> Word {
            Cpu a(s);
            switch (target) {
            case 0x1073ef70: return a.r(4) ? mode : preferences;
            case 0x10726da0: return a.r(3) < languages[i % 4];
            case 0x100b8b80: return a.r(3) % 2;
            case 0x10750b00: return fonts[i % 6];
            default: return n;
            }
        };
        check_return(suite, *source, setup_start::buildPreferences, service);
        if (i == 3)
            for (unsigned n : {1u, 121u, 232u})
                check_return(suite, *source, setup_start::buildPreferences, service, n);
    }
}

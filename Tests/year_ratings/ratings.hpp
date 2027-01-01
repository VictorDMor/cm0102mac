constexpr Word replacement = fixture + 0x4000, staff = fixture + 0x6000, playerNation = fixture + 0x7000,
               fixtureRecord = fixture + 0x8000, assignment = fixture + 0x8100, team = fixture + 0x8300,
               country = fixture + 0x8600, competition = fixture + 0x8900, catalog = fixture + 0x8a00,
               result = fixture + 0x9000, line = result + 0x194, predicate = fixture + 0x8b00;
constexpr Word staffCell = fixture + 0x20, countCell = fixture + 0x24, catalogCell = fixture + 0x28;

auto game(Word root, Word id = 2) {
    auto s = input(root);
    Cpu c(*s);
    c.set({{4, line}, {5, fixtureRecord}, {6, team}});
    c.put32(toc - 0x7be0, staffCell);
    c.put32(toc - 0x7be4, countCell);
    c.put32(toc - 0x7b5c, catalogCell);
    c.put32(staffCell, staff);
    c.put32(countCell, 10);
    c.put32(catalogCell, catalog);
    c.put32(catalog + 4, competition);
    c.put8(competition + 0x42, 4);
    c.put32(fixtureRecord, 1);
    c.put32(fixtureRecord + 0x14, assignment);
    c.put32(fixtureRecord + 0x1c, team);
    c.put32(fixtureRecord + 0x20, team + 0x260);
    c.put16(assignment + 24, 20);
    c.put32(team + 0x2c, country);
    c.put16(team + 0x1ec, 8000);
    c.put16(country + 0xac, 7001);
    c.put32(line, id);
    c.put8(line + 0x35, 10);
    c.put8(line + 0x21, 2);
    c.put8(line + 0x27, 3);
    c.put8(line + 0x2c, 1);
    c.put8(line + 0x2d, 2);
    for (Word k = 0; k < 12; ++k) c.put32(staff + 0x70 * k, k);
    c.put32(playerNation + 0x68, 45);
    c.put32(staff + 0x70 * id + 12, playerNation);
    for (Word k = 0; k < 3; ++k) c.put32(rows + 24 * k, k);
    return s;
}

void storage() {
    for (bool full : {false, true}) for (bool allocated : {false, true}) for (bool nation : {false, true}) {
        auto source = game(0x1044e6c0, 4);
        Cpu c(*source);
        c.put32(table + 8, 3);
        if (!nation) c.put32(staff + 4 * 0x70 + 12, 0);
        if (!full) {
            c.put32(table, 0);
            c.put32(table + 4, 0);
            c.put32(table + 8, 0);
        }
        const Word row = replacement + (full ? 72 : 0);
        for (Word i = 0; i < 24; ++i) c.put8(row + i, 0xa5);
        const Reply resize = [=](State& s, Word target, unsigned n) -> Word {
            Cpu a(s);
            if (n == 1) {
                require(target == (full ? 0x107751b0u : 0x10775130u), "Allocation or reallocation");
                require(!full || a.r(3) == rows, "Resize old block");
                require(a.r(full ? 4 : 3) == (full ? 403u : 400u) * 24, "Grow by 400");
                if (allocated && full) s.memory.copy_in(replacement, s.memory.copy_out(rows, 72));
                return allocated ? replacement : 0;
            }
            require(!allocated, "Alert only on allocation failure");
            if (target == 0x1077b720) require(a.r(8) == 275, "Growth error line");
            if (target == 0x10769b60) a.put32(toc - 0x7bac, running + 1);
            return 88;
        };
        c.put8(running + 1, 1);
        auto after = suite.compare(*source, owner::creditPlayer, {.reply = resize, .repeat_unobserved = true});
        Cpu a(*after);
        require(a.u32(table + 8) == (full ? 403u : 400u), "Immediate capacity change");
        require(a.u32(table + 4) == (full ? 3u : 0u) + unsigned(allocated), "Published row count");
        require(a.u32(table) == (allocated ? replacement : 0), "Lost storage on allocation failure");
        require(a.u8(running) == 1 && a.u8(running + 1) == allocated, "Reload running flag after alert");
        if (allocated) {
            require(a.u32(row) == 4 && a.u32(row + 4) == (nation ? 45u : Word(-1)), "First nation or sentinel");
            require(a.u8(row + 14) == 1 && a.u16(row + 16) == 2 && a.u16(row + 18) == 3 &&
                    a.u16(row + 20) == 5, "First appearance counters");
            require(a.u8(row + 15) == 0xa5 && a.u16(row + 22) == 0xa5a5, "Unwritten row padding");
        } else if (nation)
            for (unsigned n = 1; n <= 5; ++n)
                suite.compare(*source, owner::creditPlayer, {.reply = resize, .stop_at = n});
    }
}

void scoring() {
    constexpr auto row = rows + 48;
    const auto points = [](State& s, std::array<int, 3> expected) {
        Cpu c(s);
        require(c.i16(row + 8) == expected[0] && c.i16(row + 10) == expected[1] && c.i16(row + 12) == expected[2],
                "Weighted annual scores");
    };
    for (int type : {-1, 0, 1, 2, 3, 4, 5, 127, 128}) {
        auto source = game(0x1044e6c0);
        Cpu c(*source);
        c.put8(competition + 0x42, type);
        auto after = suite.compare(*source, owner::creditPlayer, {.repeat_unobserved = true});
        points(*after, {8, type == 2 || type == 4 ? 8 : 2, type == 4 ? 8 : type == 2 ? 4 : 2});
        require(Cpu(*after).u32(table + 4) == 3 && Cpu(*after).u8(row + 14) == 1, "Reuse third player");
    }
    for (int value : {3999, 4000, 4001, 7000, 7001}) for (int id : {-2, 0}) {
        auto source = game(0x1044e6c0);
        Cpu c(*source);
        c.put16(country + 0xac, value);
        c.put32(fixtureRecord, id);
        if (id < 0) c.put32(fixtureRecord + 0x14, 0);
        auto after = suite.compare(*source, owner::creditPlayer, {.repeat_unobserved = true});
        points(*after, {value > 7000 ? 6 : value > 4000 ? 3 : 1, value > 7000 ? 2 : value > 4000 ? 1 : 0,
                        value > 7000 ? 1 : 0});
    }
    for (Word incoming : {0u, 76u, 0xfffffff0u, 0x80000000u}) {
        auto source = game(0x1044e6c0);
        Cpu c(*source);
        c.put32(fixtureRecord + 0x14, 0);
        c.set(28, incoming);
        auto after = suite.compare(*source, owner::creditPlayer, {.repeat_unobserved = true});
        const auto score = incoming == 76 ? 38 : incoming == 0xfffffff0 ? -8 : 0;
        points(*after, {score, score, score});
    }
    for (unsigned i = 0; i < 512; ++i) {
        auto source = game(0x1044e6c0, i % 4);
        Cpu c(*source);
        c.put32(fixtureRecord, i & 1 ? 1 : Word(-2));
        if (!(i % 5)) c.put32(fixtureRecord + 0x14, 0);
        c.put8(competition + 0x42, (i / 2) % 6);
        c.put16(team + 0x1ec, random());
        c.put16(country + 0xac, random());
        c.put16(assignment + 24, random());
        for (Word at : {0x21, 0x27, 0x2c, 0x2d, 0x35}) c.put8(line + at, random());
        for (Word at = 8; at < 24; ++at) c.put8(rows + (i % 4) * 24 + at, random());
        suite.compare(*source, owner::creditPlayer, {.mutation = true, .repeat_unobserved = true});
    }
}

void selection() {
    constexpr auto entry = 0x1044e5a0;
    for (Word type : {0u, 1u, 2u, 255u}) for (Word accept : {0u, 1u, 0x100u, 0xffff0002u}) {
        auto source = game(entry);
        Cpu c(*source);
        c.set({{4, fixtureRecord}, {5, result}, {6, predicate}});
        c.put8(fixtureRecord + 0x3a, type);
        for (unsigned side = 0; side < 2; ++side) for (unsigned i = 0; i < 20; ++i) {
            const auto at = line + side * 0x664 + i * 0x4c;
            c.put32(at, i == 0 ? Word(-1) : i == 1 ? 11 : 2);
            c.put8(at + 0x1d, i == 3 ? -5 : i == 4 ? -4 : 6);
            c.put8(at + 0x35, 7);
        }
        const Reply service = [=](State& s, Word target, unsigned) -> Word {
            Cpu a(s);
            if (target == 0x10781320) {
                require(a.r(3) == staff + 2 * 0x70 && a.r(4) == fixtureRecord && a.r(12) == predicate,
                        "Annual filter vector arguments");
                a.put32(a.sp() + 0x14, a.r(2));
                a.set(2, 0x15362489);
                a.put32(fixture + 0x30, a.u32(fixture + 0x30) + 1);
                return accept;
            }
            require(target == 0x1044e6c0 && a.r(2) == toc && a.r(3) == table && a.r(5) == fixtureRecord, "Credit player");
            const Word side = a.r(4) >= line + 0x664;
            const auto offset = a.r(4) - line - side * 0x664;
            require(a.r(6) == team + side * 0x260 && offset < 11 * 0x4c && !(offset % 0x4c),
                    "Selected club and row among the first eleven");
            a.put32(fixture + 0x34, a.u32(fixture + 0x34) + 1);
            a.put8(a.r(4) + 0x36, 1);
            return 32;
        };
        auto after = suite.compare(*source, owner::recordMatch, {.reply = service, .repeat_unobserved = true});
        Cpu a(*after);
        const auto filtered = type == 1 ? 0u : 16u;
        const auto credited = (accept & 255) ? filtered : 0;
        require(a.u32(fixture + 0x30) == filtered && a.u32(fixture + 0x34) == credited, "Two sets of eligible players");
        for (Word side : {0, 0x664}) {
            require(a.u8(line + side + 10 * 0x4c + 0x36) == bool(credited) &&
                    !a.u8(line + side + 11 * 0x4c + 0x36), "Same player, position and grade at slots 11 and 12");
        }
        if (type == 0 && accept == 1)
            for (unsigned stop : {1u, 2u, 17u, 32u})
                suite.compare(*source, owner::recordMatch, {.reply = service, .stop_at = stop});
    }
    // Address arithmetic can produce a null staff pointer. The predicate
    // still receives it, without the normal stored-key comparison.
    auto source = game(entry);
    Cpu c(*source);
    c.set({{4, fixtureRecord}, {5, result}, {6, predicate}});
    c.put32(staffCell, 0);
    c.put32(line, 0);
    const Reply nullStaff = [](State& s, Word target, unsigned) -> Word {
        Cpu a(s);
        require(target == 0x10781320 && a.r(3) == 0, "Predicate receives null staff");
        a.put32(a.sp() + 0x14, toc);
        return 0;
    };
    suite.compare(*source, owner::recordMatch, {.reply = nullStaff});
}

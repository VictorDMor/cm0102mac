constexpr Word today = fixture + 0x6600, stamp = today + 8, employer = today + 0x40, nation = today + 0x300,
               profile = fixture + 0x6800, row = totals + 220 * 2, secondJob = fixture + 0x6c00;

void dates(Cpu& c, Word address, Word day, Word year) {
    c.put16(address, day);
    c.put16(address + 2, year);
    c.put8(address + 4, 0);
}

auto appointment(Word key = 3) {
    auto s = input(0x103883d0);
    Cpu c(*s);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7a9c, stamp);
    c.put32(person, key);
    c.put32(person + 28, profile);
    c.put32(profile, 2);
    c.put32(person + 36, employer);
    c.put32(person + 32, secondJob);
    c.put32(employer, 9);
    c.put32(employer + 44, nation);
    c.put32(secondJob + 44, nation);
    c.put32(nation + 104, 42);
    dates(c, person + 76, 10, 2001);
    dates(c, today, 149, 2002);
    dates(c, stamp, 147, 2002);
    c.set(5, 1);
    const auto record = key >= 84 && key < 100 ? totals + 220 * (20 + key - 84) : row;
    for (Word offset : {80, 100, 120, 140, 204, 208}) c.put32(record + offset, Word(-1));
    c.put32(record + 196, 105);
    c.put32(record + 200, 103);
    return s;
}

Word lookupReply(State& s, Word target, unsigned i) {
    Cpu c(s);
    switch (target) {
    case 0x10388d90:
        require(c.r(3) == object && c.r(4) == profile, "Discard a reused non-player index");
        return 0;
    case 0x103883d0:
        require(c.r(3) == object && c.r(4) == person && c.r(5) == 1, "Retry the original request");
        return row;
    case 0x107156f0:
        require(c.r(3) == stack - 0x48 && c.r(4) == 13 && c.r(5) == 11 && c.r(6) == 1975 &&
                    c.r(7) == Word(-1), "Initial end date");
        dates(c, c.r(3), 346, 1975);
        return c.r(3);
    case 0x10718130: return Word(c.i16(c.r(3))) - (c.r(4) >> 16);
    default: return service(s, target, i);
    }
}

void appointments() {
    const auto check = [](State& s) {
        return suite.compare(s, owner::manager, {.reply = lookupReply, .repeat_unobserved = true});
    };
    const auto stop = [](State& s, unsigned n) {
        for (unsigned i = 1; i <= n; ++i) suite.compare(s, owner::manager, {.reply = lookupReply, .stop_at = i});
    };
    {
        auto s = appointment();
        Cpu c(*s);
        auto result = check(*s);
        Cpu out(*result);
        require(out.r(3) == row && out.u32(row + 140) == 3 && out.u32(row + 196) == 0 && out.u32(row + 200) == 0 &&
                    out.u32(row + 204) == 42 && out.u32(row + 208) == 42, "Both jobs update their country");
        for (Word i : {80, 100, 120}) {
            require(out.u32(row + i) == 9 && out.u32(row + i + 4) == c.u32(person + 76) &&
                        out.u16(row + i + 14) == (i == 80 ? 1975 : 2002), "First manager spell");
        }
        stop(*s, 1);
        auto changed = suite.compare(*s, owner::manager, {.reply = lookupReply, .change = replace(row + 204, nation + 104, 55)});
        require(Cpu(*changed).u32(row + 204) == 42 && Cpu(*changed).u32(row + 208) == 55, "Reload the other country");
        c.set(5, 0x100);
        require(!Cpu(*check(*s)).r(3), "Read only skips empty row");
        c.set(5, 1);
        c.put32(row + 140, 7);
        require(Cpu(*check(*s)).r(3) == row, "Reused profile");
        stop(*s, 2);
        c.put32(person + 28, 0);
        require(!Cpu(*check(*s)).r(3), "No profile");
        c.set(4, 0);
        require(!Cpu(*check(*s)).u8(running), "No person");
        stop(*s, 4);
        c.set(4, missing);
        suite.compare(*s, owner::manager, {.fault = true, .repeat_unobserved = true});
    }
    for (Word key : {83, 84, 99, 100}) {
        for (Word kind : {0, 1, 5, 255}) {
            auto s = appointment(key);
            Cpu c(*s);
            c.put8(person + 107, kind);
            const bool human = key >= 84 && key < 100;
            const auto expected = !human ? row : !kind || kind == 5 ? 0 : totals + (key - 84 + 20) * 220;
            require(Cpu(*check(*s)).r(3) == expected, "Human manager bounds and status");
        }
    }
    for (Word jobs : {0, 1, 2, 3}) {
        auto s = appointment();
        Cpu c(*s);
        c.put32(row + 140, 3);
        c.put32(row + 204, 42);
        c.put32(row + 208, 42);
        if (!jobs) {
            c.put32(person + 36, 0);
            c.put32(person + 32, 0);
        } else if (jobs == 1) {
            c.put32(employer + 44, 0);
            c.put32(secondJob + 44, 0);
        } else if (jobs == 2) {
            c.put32(row + 100, 6);
            c.put32(row + 120, 8);
            c.put32(person + 36, 0);
        }
        auto result = check(*s);
        require(Cpu(*result).u32(row + 196) == 105 && Cpu(*result).u32(row + 200) == 103, "No country change");
    }
    for (int diff : {-1, 0, 1}) {
        for (Word year : {2001, 2002, 2003}) {
            auto s = appointment();
            Cpu c(*s);
            dates(c, stamp, Word(149 + diff), year);
            auto result = check(*s);
            const bool later = year > 2002 || (year == 2002 && diff > 0);
            require(Cpu(*result).u32(row + 80) == (later ? Word(-1) : 9), "Career start gate");
        }
    }
    for (Word length : {38, 39, 40, 99, 100, 101}) {
        for (Word same : {0, 1, 2, 3}) {
            auto s = appointment();
            Cpu c(*s);
            c.put32(row + 80, 14);
            c.put32(row + 100, 9);
            c.put32(row + 120, same ? 14 : 7);
            dates(c, row + 84, 149 - length, 2002);
            dates(c, row + 104, 1, 2002);
            dates(c, row + 112, 101, 2002);
            dates(c, row + 124, same == 3 ? 149 - length : 1, same == 1 ? 2001 : 2002);
            dates(c, row + 132, 40, 2002);
            auto result = check(*s);
            Cpu out(*result);
            require(out.u32(row + 100) == (length > 100 ? 14 : 9) &&
                        out.u16(row + 132) == (same == 3 || length < 39 ? 149 : 40), "Strict duration and same start");
            if (length == 38 && !same) stop(*s, 4);
        }
    }
}

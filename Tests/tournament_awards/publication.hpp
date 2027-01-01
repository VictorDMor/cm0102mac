constexpr Word manager = fixture + 0x2100, rankings = fixture + 0x2300, firstAward = fixture + 0x2600;

struct Dates {
    enum Match { exact, wrongDay, wrongYear, first, second, third } match = exact;

    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        c.put32(output, i);
        if (target == 0x107156f0) {
            const auto n = c.u32(output + 4) + 1;
            c.put32(output + 4, n);
            bool miss = match == wrongDay || (match >= first && n != Word(match - first + 1));
            c.put16(c.r(3), 101 + miss);
            c.put16(c.r(3) + 2, c.r(6) + (match == wrongYear));
            c.put32(c.r(3) + 4, 0x91aa0000 | n);
            return c.r(3);
        }
        if (target == 0x10738c00 || target == 0x10738c20) {
            require(c.r(3) == c.sp() + 0x48, "Shared European list");
            c.put32(c.r(3), target == 0x10738c00 ? 33 : 0);
            return c.r(3);
        }
        require(c.r(3) == group, "Award owner");
        Word prize = c.r(5);
        if (target == 0x104455b0) {
            require(c.r(4) == 12 && c.r(5) == candidate && c.r(9) == 2, "Cup player selector");
            prize = c.r(6);
        } else if (target == 0x104462b0) {
            require(c.r(4) == 12, "Cup team selector");
        } else {
            require(c.r(4) == candidate, "Publication date");
            if (target == 0x104449c0 && c.r(10)) {
                require(c.u32(c.r(10)) == 33 && c.r(7) == 11, "Shared list and continent");
                constexpr Word masks[] = {1, 6, 56, 64};
                const auto n = c.u32(output + 8);
                require(n < 4 && c.r(8) == masks[n], "Position order");
            } else if (target == 0x104449c0) {
                require(c.r(7) == 8 + (prize - firstAward) / 4 && !c.r(8), "Legacy continent order");
            } else if (target == 0x10444580) {
                require(c.u32(c.sp() + 0x3c) == 2 + (prize - firstAward) / 4, "Legacy ranking category");
            } else require(target == 0x10444e80, "Unexpected publication");
            if (target != 0x10444e80) require(c.r(6) == rankings, "Annual ratings");
        }
        const auto n = c.u32(output + 8);
        require(prize >= firstAward && prize < firstAward + 20 && n < 6, "Award slot");
        c.put32(output + 12 + n * 4, (prize - firstAward) / 4);
        c.put32(output + 8, n + 1);
        return 0x250 + i;
    }
};

void calendar(Word entry, Rewrite fn, std::initializer_list<Word> expected) {
    auto s = input(entry);
    Cpu c(*s);
    for (unsigned i = 0; i < 5; ++i) c.put32(awards + i * 4, firstAward + 4 * i);
    Word value = 10;
    for (int slot : {-0x7974, -0x7a70, -0x6b9c}) {
        c.put32(toc + slot, fixture + 16 * value);
        c.put32(fixture + 16 * value, value);
        ++value;
    }
    c.put32(toc - 0x7bc0, fixture + 16 * 12);
    c.put32(toc - 0x7bb4, manager - 4);
    c.put32(manager - 4, manager);
    c.put32(manager + 16, rankings);
    c.put16(candidate, 101);
    c.put16(candidate + 2, 2002);
    const auto check = [&](Dates::Match match, std::initializer_list<Word> prizes) {
        auto result = suite.compare(*s, fn, {.reply = Dates{match}, .repeat_unobserved = true});
        Cpu out(*result);
        require(out.u32(output + 8) == prizes.size(), "Prize count");
        unsigned n = 0;
        for (Word slot : prizes) require(out.u32(output + 12 + 4 * n++) == slot, "Prize order");
        return out.u32(output);
    };
    const auto calls = check(Dates::exact, expected);
    for (unsigned i = 1; i <= calls; ++i) suite.compare(*s, fn, {.reply = Dates{}, .stop_at = i});
    check(Dates::wrongYear, {});
    check(Dates::wrongDay, {});
    if (entry == 0x106b3070) {
        check(Dates::first, {0});
        check(Dates::second, {0, 1});
        check(Dates::third, {2, 3, 4});
    }
    if (entry == 0x1044c9e0) {
        for (Word year : {0, 1, 4, 1995, 1996, 1997, 1999, 2000, 65535}) {
            c.put16(candidate + 2, year);
            require(!check(Dates::exact, {}), "Never build a Cup date between tournaments");
        }
        for (Word year : {2, 1994, 1998, 2006, 65534}) {
            c.put16(candidate + 2, year);
            check(Dates::exact, expected);
        }
    } else {
        c.put16(candidate + 2, 2000);
        check(Dates::exact, expected);
    }
    c.put16(candidate + 2, 2001);
    require(!check(Dates::exact, {}), "No date constructor in 2001");
    auto live = suite.compare(*s, fn, {.reply = Dates{}, .change = replace(candidate + 2, candidate, (101u << 16) | 2002u)});
    require(Cpu(*live).u32(output + 8) == expected.size(), "Read current year from memory");
    c.put16(candidate + 2, 2002);
    c.put32(group + 4, missing);
    suite.compare(*s, fn, {.reply = Dates{}, .fault = true});
    c.set(4, missing);
    suite.compare(*s, fn, {.fault = true});
}
void publication() {
    calendar(0x1044c9e0, owner::publishWorldCup, {0, 1});
    calendar(0x105e5080, owner::publishEurope, {0, 1, 2, 3});
    calendar(0x106b3070, owner::publishLegacy, {0, 0, 1, 2, 3, 4});
}

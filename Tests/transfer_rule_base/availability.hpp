#pragma once
void availability() {
    constexpr Word match = fixture + 0x6000, home = clubs, away = clubs + 584, other = clubs + 1168,
                   loan = contracts + 128, primary = contracts + 256, cache = cells + 24,
                   friendlies = cells + 28, statistics = cells + 32, competition = match + 256;
    auto s = input(0x105c47d0, random);
    Cpu c(*s);
    c.put32(toc - 0x7b78, cache);
    c.put32(toc - 0x7b54, friendlies);
    c.put32(toc - 0x7b34, statistics);
    c.put32(friendlies, fixture + 0x6100);
    c.put32(statistics, fixture + 0x6200);
    c.put32(match + 20, competition);
    c.put32(match + 28, home);
    c.put32(match + 32, away);
    c.set({{4, staff}, {5, match}});
    struct Scenario {
        Word club = home, parent = 2, type = 0, flags = 0;
        bool special = false, friendly = false, excluded = false;
        bool primaryFound = true, onLoan = true, cups = false, versusParent = false;
        Word first = 0, second = 0;
    } test;
    const auto lookup = [&](State& state, Word target, unsigned) -> Word {
        Cpu in(state);
        switch (target) {
        case 0x104abf40:
        case 0x10494d20:
            require(in.r(4) == competition && in.r(3) == in.u32(target == 0x104abf40 ? statistics : friendlies),
                    "Competition filter");
            return target == 0x104abf40 ? test.special : test.friendly;
        case 0x10082f20:
        case 0x10083110:
            require(in.r(3) == contracts && in.r(4) == staff, "Contract lookup");
            if (target == 0x10082f20) return test.primaryFound ? primary : 0;
            return test.onLoan ? loan : 0;
        case 0x100c7d00:
            require(in.r(3) == home, "Home range check");
            return test.excluded;
        default: throw std::logic_error("Unexpected availability service");
        }
    };
    const auto check = [&](Scenario scenario, Word expected) {
        test = scenario;
        c.put8(object + 23, test.flags);
        c.put32(staff + 36, test.club);
        c.put32(test.club + 48, test.first);
        c.put32(test.club + 52, test.second);
        c.put32(primary + 4, test.parent);
        c.put8(primary + 56, test.type);
        c.put8(loan + 28, test.cups);
        c.put8(loan + 29, test.versusParent);
        auto result = suite.runCase(*s, owner::availability, lookup);
        Cpu out(*result);
        require(out.r(3) == expected, "Match restriction");
        if (expected == 11) require(out.u32(cache) == primary, "Last parent contract");
    };
    check({.type = 23}, 3);
    check({.type = 0xfe}, 10);
    check({.flags = 0xff, .onLoan = false}, 0);
    check({.special = true}, 0);
    check({.friendly = true}, 0);
    check({.excluded = true}, 0);
    check({.club = other}, 0);
    check({.club = away, .parent = 0, .first = competition}, 11);
    check({.parent = 1, .second = competition}, 11);
    check({.primaryFound = false, .cups = true}, 0);
    check({.cups = true, .versusParent = true}, 0);
    check({.cups = true}, 0);
    auto changed = suite.compare(*s, owner::availability, {.reply = lookup, .on_write = replace(cache, primary + 4, 1)});
    require(Cpu(*changed).r(3) == 11, "Parent changed before the second lookup");
    c.put32(toc - 0x7b78, missing);
    suite.compare(*s, owner::availability, {.reply = lookup, .fault = true});
}

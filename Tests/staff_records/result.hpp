constexpr Word match = fixture + 0x10100, stats = fixture + 0x11000;
auto matchInput(Word mask, Word first, Word second, bool alternate) {
    auto s = standings(0x10381630, 2);
    Cpu c(*s);
    c.set({{4, match}, {5, stats}});
    c.put32(match, 2);
    c.put32(match + 20, league);
    c.put8(match + 58, 2);
    c.put8(match + 71, 255);
    c.put8(match + (alternate ? 71 : 67), first);
    c.put8(match + (alternate ? 72 : 68), second);
    c.put16(league + 24, 18);
    for (Word i : {0, 1}) {
        c.put32(match + 28 + 4 * i, team(i));
        if (!(mask & (1u << i))) c.put32(team(i) + 144, 0);
        c.put32(team(i) + 48, league);
        c.put16(team(i) + 492, i ? 9000 : 6001);
        c.put32(season(i) + 196, i ? 558 : 1228);
        c.put32(season(i) + 216, i ? 2273 : 1408);
        const Word side = stats + i * 0x664;
        c.put8(side + 0x120, i ? 3 : 0);
        c.put8(side + 0x128, i ? 9 : 2);
        c.put8(side + 0x129, i ? 6 : 1);
        c.put8(side + 0x12a, 1);
    }
    return s;
}
Word matchService(State& s, Word target, unsigned i) {
    Cpu c(s);
    if (target == 0x10451ca0) {
        require(c.r(3) == league && c.r(4) == match && c.r(5) < 2 && c.r(6) == stack - 40, "Stage arguments");
        c.put32(c.r(6), c.r(5) + 1);
        return 0x47000d;
    }
    if (target == 0x100c7d00) {
        require(c.r(3) == team(0) || c.r(3) == team(1), "National team query");
        return 0x100 + c.u8(c.r(3) + 20);
    }
    return rankings(s, target, i);
}
void resultChecks() {
    auto run = [](auto& s) {
        return suite.compare(*s, owner::result, {.reply = matchService, .repeat_unobserved = true});
    };
    for (bool extra : {false, true}) for (Word mask : {0, 1, 2, 3}) {
        for (Word goals : {0, 1, 2}) {
            auto s = matchInput(mask, goals, 1, extra);
            auto outcome = run(s);
            Cpu c(*outcome);
            for (Word i : {0, 1}) {
                const bool present = mask & (1u << i);
                const Word own = i ? 1 : goals, other = i ? goals : 1;
                const auto at = season(i);
                require(c.u16(at + 148) == (present ? 11 : 10) &&
                        c.u16(at + (own == other ? 152 : own > other ? 150 : 154)) == present &&
                        c.u32(at + 156) == (present ? own : 0) && c.u32(at + 160) == (present ? other : 0),
                        "Result and goal totals");
            }
            if (mask == 2)
                require(c.u32(season(1) + 196) == 558 + (goals == 1 ? 300 : goals ? 900 : 0),
                        "No home manager leaves the unweighted result");
        }
    }

    auto s = matchInput(3, 0, 3, false);
    // The away winner earns 1944 in both monthly fields but the original
    // adds the losing side's 136 points to its annual club score.
    auto outcome = run(s);
    Cpu o(*outcome);
    require(o.u32(season(0) + 192) == 136 && o.u32(season(0) + 196) == 1364 &&
            o.u32(season(1) + 192) == 1944 && o.u32(season(1) + 212) == 1944 &&
            o.u32(season(1) + 216) == 4217 && o.u32(season(1) + 196) == 694, "Away annual score");
    for (unsigned i = 1; i <= 6; ++i) suite.compare(*s, owner::result, {.reply = matchService, .stop_at = i});
    suite.compare(*s, owner::result, {.reply = matchService, .change = replace(season(0) + 192, team(1) + 48, 0)});
    for (Word i : {0, 1}) {
        Cpu c(*s);
        c.put32(team(i) + 48, 0);
        c.put32(team(i) + 56, league);
        c.put8(team(i) + 20, 1);
    }
    auto national = run(s);
    Cpu n(*national);
    require(n.u32(season(1) + 216) == 4217 && n.u32(season(1) + 200) == 136 &&
            n.u32(season(0) + 200) == 136, "Alternate league and international scores");
    Cpu c(*s);
    c.put32(team(0) + 56, 0);
    c.put32(team(1) + 56, 0);
    require(Cpu(*run(s)).u32(season(1) + 216) == 2273, "Cup skipped for league points");
    c.put8(match + 58, 1);
    require(Cpu(*run(s)).u16(season(0) + 148) == 10, "Skipped fixture");
    c.put8(match + 58, 2);
    for (Word i = 0; i < 64; ++i) {
        c.put16(league + 24, random());
        c.put16(season(0) + 148, i ? random() : 32767);
        for (Word side : {0, 1}) {
            c.put16(team(side) + 492, random());
            c.put32(season(side) + 192, random());
            for (Word x : {0x120, 0x128, 0x129, 0x12a}) c.put8(stats + side * 0x664 + x, random());
        }
        run(s);
    }
    for (Word at : {match + 28, match + 32, division, match + 20}) {
        auto broken = matchInput(3, 1, 2, false);
        Cpu(*broken).put32(at, missing);
        suite.compare(*broken, owner::result, {.reply = matchService, .fault = true, .repeat_unobserved = true});
    }
    for (Word side : {0, 1}) {
        c.set(5, side ? fixture + 0x14d00 : missing);
        suite.compare(*s, owner::result, {.reply = matchService, .fault = true, .repeat_unobserved = true});
    }
}

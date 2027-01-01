constexpr Word reportData = fixture + 0x10300, press = active + 48, adjusted = press + 8;
auto finalInput(Word root) {
    auto s = cupInput(root);
    Cpu c(*s);
    c.set({{5, match}, {6, reportData}});
    c.put32(toc - 0x7be0, active + 12);
    c.put32(active + 12, people);
    c.put32(toc - 0x7b40, active + 16);
    c.put32(active + 16, transferOffice);
    c.put32(transferOffice + 0x988, shortlist);
    c.put32(shortlist + 16, 5);
    c.put32(toc - 0x7b94, press);
    c.put32(press, table);
    c.put32(match, 0);
    c.put32(table, league);
    c.put32(match + 20, league);
    c.put32(match + 28, team(0));
    c.put32(match + 32, team(1));
    c.put8(league + 66, 1);
    c.put32(team(1) + 44, nation);
    c.put32(team(1) + 128, coach(0));
    c.put16(team(1) + 492, 1200);
    for (Word i = 0; i < 8; ++i) c.put32(coach(i), i);
    c.put32(coach(1) + 28, employer);
    c.put32(coach(1) + 20, profile);
    c.put32(coach(4), 100);
    c.put32(coach(4) + 20, profile);
    c.put32(coach(5) + 20, profile);
    c.put32(coach(5) + 36, team(1));
    for (Word i : {1, 2, 4, 5}) c.put32(team(1) + 152 + i * 4, coach(i));
    dates(c, contract + 40, 1, 1999);
    c.put8(contract + 76, 1);
    c.put8(contract + 96, 0xa2);
    c.put32(contract + 64, 301);
    c.put_f64(RandomPool::factors + 8, 6.1);
    c.put_f64(RandomPool::factors + 16, 1);
    c.put_f64(RandomPool::factors + 32, 0.95);
    c.put_f64(RandomPool::factors + 40, 0.9);
    c.put_f64(RandomPool::factors + 48, 4);
    c.put_f64(RandomPool::factors + 56, 0.5);
    for (Word side : {reportData, reportData + 0x664}) {
        for (Word i = 0; i < 20; ++i) {
            const Word slot = side + 404 + 76 * i;
            c.put32(slot, i >= 1 && i <= 4 ? i : i == 19 ? 6u : Word(-1));
            c.put8(slot + 50, -1);
        }
    }
    return s;
}

struct FinalService {
    Word national = 1, gate = 1, result = totals;
    bool noContract = false, unrelated = false, removeProfile = false;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x10303560:
            require(c.r(3) == stats && c.r(4) == profile && c.r(5) == 2 && c.r(6) == 1 && c.f(1) == 6.5,
                    "League appearance count");
            c.set_f(1, c.f64(stats));
            return 0;
        case 0x100cab10:
            require(c.r(3) == coach(1) && c.r(4) == nation && c.r(5) == 1, "Manager and team nation");
            return gate;
        case 0x103883d0:
            require(c.r(3) == object && c.r(4) == coach(1) && c.r(5) == 1, "Coach totals after title");
            return result;
        case 0x10780fc0: {
            require(c.f(1) == c.i16(league + 24) && c.f(2) == 4, "Cup points factor");
            c.put32(c.sp() + 20, toc);
            c.set(2, missing);
            auto squared = c.f(1) * c.f(1);
            c.set_f(1, squared * squared);
            return 0;
        }
        case 0x100d3570:
            require(c.r(3) == coach(5) && c.r(5) == 1, "Squad effect excludes the manager and unmatched staff");
            c.put32(adjusted, c.r(4));
            return 0;
        case 0x10082f90:
            require(c.r(3) == contract && c.r(4) == coach(5) && c.r(5) == team(1), "Specific club contract");
            if (removeProfile) c.put32(coach(5) + 20, 0);
            return noContract ? 0 : contract;
        case 0x10718130:
            require(c.r(3) == today && c.r(4) == c.u32(contract + 40), "Length of contract");
            return c.u32(contract + 64);
        case 0x1036d240:
            require(c.r(3) == shortlist && c.r(4) == team(1) && c.r(5) == coach(5) && !c.r(6) && !c.r(7),
                    "Match against the club's shortlist");
            return unrelated ? 0 : shortlist;
        case 0x10080d30:
            require(c.r(3) == contract && c.r(4) == coach(5) && c.f(1) == 1 && !c.r(5) && !c.r(6) &&
                    c.r(7) == Word(-1) && c.r(10) == 1, "Contract review");
            c.put32(reviewed, c.u32(reviewed) + 1);
            return 0;
        case 0x100c7d00: require(c.r(3) == team(1), "Cup winner"); return national;
        case 0x102aed80: require(c.r(3) == table && c.r(4) == league, "International final"); return national;
        case 0x102b70a0: require(c.r(3) == table && c.r(4) == league, "Clear competition"); return 0;
        case 0x102b7140: require(c.r(3) == table && c.r(5) == league, "Clear team"); return 0;
        case 0x106a6e60:
            require(c.r(3) == table && c.r(4) == team(1) && c.r(5) == league, "Trophy media event");
            c.put32(notified, c.u32(notified) | (1u << c.r(6)));
            return 0;
        default: return clubService(s, target, n);
        }
    }
};

void finalChecks() {
    for (auto [entry, fn, place] : {
             std::tuple<Word, Rewrite, Word>{0x10383410, owner::winFinal, 0},
             {0x10383b70, owner::loseFinal, 1}, {0x10384020, owner::placeFinal, 2}}) {
        auto s = finalInput(entry);
        Cpu c(*s);
        auto run = [&](FinalService services = {}) {
            return suite.compare(*s, fn, {.reply = services, .repeat_unobserved = true});
        };
        auto out = run();
        Cpu o(*out);
        require(o.u32(logRows) == 5 && o.u32(logged(o, 0, coach(1), place, 1)) == 138, "Podium note");
        logged(o, 1, coach(0), place, 1);
        logged(o, 2, coach(2), place, 1);
        logged(o, 3, coach(3), place, 1);
        logged(o, 4, coach(6), place, 1);
        require(o.u8(clubNote + 8) == place && o.u32(clubNote + 12) == 138, "Club podium");
        if (!place) {
            require(o.u16(totals + 144) == 1 && o.u32(totals + 192) == 14280 &&
                        o.u32(totals + 200) == 14280 && o.u32(totals + 212) == 14280,
                    "Half of reputation to the fourth power");
            require(o.u32(adjusted) == 15 && o.u32(reviewed) == 1 && o.u32(notified) == 10,
                    "Squad member outside the final still gets a review");
        }
        auto stops = [&](unsigned count) {
            for (unsigned i = 1; i <= count; ++i) suite.compare(*s, fn, {.reply = FinalService{}, .stop_at = i});
        };
        stops(place == 0 ? 21 : place == 1 ? 9 : 12);
        suite.compare(*s, fn, {.reply = FinalService{}, .change = replace(team(1) + 144, team(1) + 128, 0)});
        const Word strength = 400 - 100 * place, side = reportData + 0x664;
        require(o.u16(side + 396) == 13 * strength && o.u16(side + 398) == 13 * strength / 2 &&
                o.u16(side + 400) == 13 * strength / 2, "Manager rating floors");
        auto home = run({0, 0});
        require(Cpu(*home).u16(side + 398) == 13 * strength, "Nation check keeps the full second weight");
        c.put32(match + 28, team(1));
        c.put32(match + 32, team(0));
        c.put8(league + 66, 0);
        for (Word initial : {0, 1, 5000, 9000, 9999, 0x7fff}) {
            for (Word field : {396, 398, 400}) c.put16(reportData + field, initial);
            auto changed = run();
            const auto increased = std::int16_t(initial + Word(13 * strength / 6.1));
            const auto expected = std::clamp<int>(increased, 13 * strength, 10000);
            for (Word field : {396, 398, 400})
                require(Cpu(*changed).i16(reportData + field) == expected, "Report applies the floor after narrowing");
        }
        for (Word reputation : {0x8000, 6400, 6500, 7000, 10001}) {
            c.put16(team(1) + 492, reputation);
            run();
        }
        c.put16(league + 24, 22);
        c.put16(team(1) + 492, 9999);
        auto ceiling = run();
        require(Cpu(*ceiling).i16(team(1) + 492) == 10000, "Club reputation ceiling");
        c.put16(team(1) + 492, 1200);
        c.put16(league + 24, 13);
        if (!place) {
            run({.result = 0});
            run({.noContract = true});
            run({.unrelated = true});
            c.put32(shortlist + 16, 3);
            run();
            c.put32(shortlist + 16, 5);
            c.put32(contract + 64, 300);
            require(!Cpu(*run()).u32(reviewed), "300 days excluded");
            c.put32(contract + 64, 301);
            c.put32(active + 16, 0);
            run();
            c.put32(active + 16, transferOffice);
            c.put8(contract + 76, -128);
            for (Word role : {0, 1, 2, 3, 4, 5, 6, 15}) {
                c.put8(contract + 96, role);
                auto check = run();
                require(Cpu(*check).u32(reviewed) == ((role && role < 4) || role == 5), "Review roles");
                require(Cpu(*check).i8(contract + 76) == -28, "Signed bonus");
            }
            for (Word level : {10, 11, 12, 13}) for (Word start : {1200, 2300, 4400, 4401}) {
                c.put16(league + 24, level);
                c.put16(team(1) + 492, start);
                auto media = run();
                Cpu r(*media);
                require(r.u32(notified) == (level <= 10 ? 0 : level > 12 || r.i16(team(1) + 492) < 2500 ? 10 : 2),
                        "Media thresholds after club boost");
                require(bool(r.u32(adjusted)) == (r.i16(team(1) + 492) <= int(400 * level)),
                        "Recheck club strength before each squad member");
            }
            c.put32(press, 0);
            run();
        }
        c.put32(coach(1) + 28, 0);
        c.put32(team(1) + 128, 0);
        run();
        c.put32(team(1) + 144, 0);
        c.put32(team(1) + 156, 0);
        run();
        for (Word i = 0; i < 20; ++i) c.put32(reportData + 404 + i * 76, Word(-1));
        c.put32(active + 12, 0);
        c.put32(reportData + 404, 0);
        run();
        c.put32(match + 20, missing);
        suite.compare(*s, fn, {.reply = FinalService{}, .fault = true, .repeat_unobserved = true});
        c.set(6, 0);
        stops(4);
        run();
        c.set(5, 0);
        run();
        c.set(4, 0);
        run();
    }
}

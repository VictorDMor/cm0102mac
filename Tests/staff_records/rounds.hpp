constexpr Word federation = fixture + 0x13500;
auto cupInput(Word root) {
    auto s = eventInput(root);
    Cpu c(*s);
    c.put32(toc - 0x7a64, federation);
    c.put32(federation, table);
    c.put32(league, 138);
    c.put16(league + 24, 13);
    c.put_f64(RandomPool::factors + 64, 2.0);
    c.set({{4, team(1)}, {5, league}, {6, 0x8400ffba}, {7, 0x11340035}, {8, 0x66110003}});
    return s;
}

struct RoundService {
    Word national = 0, result = totals;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x104648c0: require(c.r(3) == 0x11340035, "Round number"); return 0x55aafff6;
        case 0x103883d0:
            require(c.r(3) == object && c.r(4) == coach(1) && c.r(5) == 1, "Competition manager");
            return result;
        case 0x10780fc0:
            require(c.f(1) == 13 && c.f(2) == 2, "Qualification factor");
            c.put32(c.sp() + 20, toc);
            c.set(2, missing);
            c.set_f(1, c.f(1) * c.f(1));
            return 0;
        case 0x100c7d00: require(c.r(3) == team(1), "Team classification"); return national;
        case 0x102aed80:
            require(c.r(3) == table && (c.r(4) == league || !c.r(4)), "Check competition on exit");
            c.put32(federation, division);
            return national;
        case 0x102b7140:
            require(c.r(3) == division && c.r(4) == team(1) && c.r(5) == league, "Expire assignment");
            c.put32(federation, 0);
            return 0;
        default: return eventService(s, target, n);
        }
    }
};

void roundChecks() {
    for (auto [entry, fn, code, calls] : {
             std::tuple<Word, Rewrite, Word, unsigned>{0x10384500, owner::qualify, 3, 6},
             {0x103846e0, owner::knockedOut, 4, 5}, {0x10384820, owner::groupExit, 7, 4}}) {
        auto s = cupInput(entry);
        Cpu c(*s);
        auto run = [&](Word national = 0, Word row = totals) {
            return suite.compare(*s, fn, {.reply = RoundService{national, row}, .repeat_unobserved = true});
        };
        auto stops = [&](unsigned count) {
            for (unsigned n = 1; n <= count; ++n) suite.compare(*s, fn, {.reply = RoundService{1}, .stop_at = n});
        };
        stops(calls);
        for (Word flag : {0x8000u, 0x8001u}) {
            auto result = run(flag);
            Cpu o(*result);
            Word data = logged(o, 0, coach(1), code, 1);
            require(o.u32(data) == 138 && o.i32(data + 4) == -70 &&
                        (code == 7 || o.i32(data + 8) == -10), "Event competition and stage");
            if (code == 3) {
                require(o.u32(totals + 192) == 507 && o.u32(totals + 212) == 507 &&
                        o.u32(totals + 196) == (flag & 1 ? 100 : 607) &&
                        o.u32(totals + 200) == (flag & 1 ? 507 : 0) && o.u32(totals + 216) == 100,
                        "Qualification points outside the league month");
            } else require(o.u32(federation) == (flag & 1 ? 0 : division), "Exit action");
        }
        suite.compare(*s, fn, {.reply = RoundService{}, .change = replace(today + 4, today, 0x00010404)});
        if (code == 3) {
            for (Word weight : {0, 0x7f, 0x80, 0xff}) {
                c.set(8, weight);
                auto negative = run();
                require(Cpu(*negative).i32(totals + 212) == 169 * std::int8_t(weight), "Signed qualification weight");
            }
            run(0, 0);
            c.set(5, 0);
            suite.compare(*s, fn, {.reply = RoundService{}, .fault = true});
        }
        c.put32(team(1) + 144, 0);
        c.set(5, league);
        auto noCoach = run(1);
        require(!Cpu(*noCoach).u32(logRows) && (code == 3 || !Cpu(*noCoach).u32(federation)), "No coach to log");
        c.set(5, 0);
        run();
        c.set(5, missing);
        suite.compare(*s, fn, {.reply = RoundService{}, .fault = true, .repeat_unobserved = true});
        c.set(4, 0);
        stops(4);
        auto halt = run();
        require(!Cpu(*halt).u8(running), "Missing cup team stops the game");
    }
}

constexpr Word hall = fixture + 0x13000, period = hall + 0x100, region = period + 0x40;
auto endPeriod(Word root, int count = 4) {
    auto s = input(root);
    Cpu c(*s);
    c.put32(toc - 0x7414, hall);
    c.put32(hall, hall + 4);
    c.put32(toc - 0x7be0, hall + 8);
    c.put32(hall + 8, people);
    c.put32(toc - 0x7a70, hall + 12);
    c.put32(hall + 12, 15);
    c.put32(profiles, Word(count - 16));
    dates(c, today, 0, 2002);
    c.put16(object + 20, 11);
    c.put16(object + 22, 2001);
    c.put32(period, nation);
    c.put32(period + 4, region);
    c.put32(region + 8, 15);
    c.put32(nation + 104, 42);
    c.put8(nation + 288, 2);
    c.set(4, root == 0x103861e0 ? period : today);
    for (int i = 0; i < count; ++i) {
        auto at = season(i);
        c.put32(at + 140, i == 3 ? Word(-1) : Word(i));
        for (Word offset : {192, 196, 200, 212, 216}) c.put32(at + offset, 1000 * i + offset);
        c.put32(at + 204, i == 0 || i == 2 ? 42 : 43);
        c.put32(at + 208, i == 1 || i == 2 ? 42 : 43);
    }
    return s;
}
Word rankingService(State& s, Word target, unsigned call) {
    Cpu c(s);
    if (target == 0x10718360) {
        require(c.r(3) == today, "Get month");
        return 0x200;
    }
    if (target == 0x103869a0) {
        require(c.r(3) == object, "Clear all monthly scores");
        return 0;
    }
    require(c.r(3) == hall + 4, "Hall of Fame receiver");
    auto i = (c.r(4) - people) / 112;
    require(c.r(4) == coach(i) && i < 3, "Hall of Fame manager");
    if (target == 0x101409c0) require(c.r(5) == 1000 * i + 192, "Default ranking");
    else {
        const Word points[] = {196, 1200, 4396};
        require(target == 0x10140a90 && c.r(5) == 42 && c.r(6) == points[i], "National ranking");
    }
    return 300 + call;
}
void periodChecks() {
    auto inspect = [](auto& s, Rewrite fn, unsigned stops = 0) {
        auto result = suite.compare(*s, fn, {.reply = rankingService, .repeat_unobserved = true});
        for (unsigned i = 1; i <= stops; ++i)
            suite.compare(*s, fn, {.reply = rankingService, .stop_at = i});
        return result;
    };
    for (int count : {-1, 0, 4}) {
        auto january = endPeriod(0x103868c0, count);
        auto after = inspect(january, owner::calendar, count > 0 ? 6 : 0);
        Cpu c(*after);
        require(!c.u16(object + 20) && c.u16(object + 22) == 2002, "New January");
        for (int n = 0; n < count; ++n)
            require(!c.u32(season(n) + 192) && c.u32(season(n) + 196) == Word(1000 * n + 196),
                    "Calendar scores reset even for vacant rows");
        auto end = endPeriod(0x103861e0, count);
        auto next = inspect(end, owner::totals, count > 0 ? 3 : 0);
        if (count > 0) {
            Cpu q(*next);
            require(!q.u32(season(0) + 196) && q.u32(season(0) + 200) == 200 &&
                    q.u32(season(1) + 196) == 1196 && !q.u32(season(1) + 200) &&
                    !q.u32(season(2) + 196) && !q.u32(season(2) + 200) &&
                    q.i32(season(2) + 204) == -1 && q.i32(season(2) + 208) == -1 &&
                    q.u32(season(3) + 200) == 3200, "Separate and joint country submissions");
        }
    }
    auto j = endPeriod(0x103868c0);
    suite.compare(*j, owner::calendar, {.reply = rankingService, .change = replace(season(0) + 192, profiles, Word(-15))});
    Cpu a(*j);
    a.put16(today, 3);
    a.put16(object + 20, 0);
    inspect(j, owner::calendar, 3);
    a.put16(object + 22, 2002);
    require(Cpu(*inspect(j, owner::calendar)).u32(season(0) + 192) == 192, "Unchanged day");
    a.set(4, missing);
    suite.compare(*j, owner::calendar, {.reply = [=](State&, Word, unsigned) { return 0; }, .fault = true});

    // A ranking callback can affect which keys and how many rows the
    // next search sees. No pointer into the table may survive the call.
    for (bool shrink : {false, true}) {
        auto periodEnd = endPeriod(0x103861e0);
        Cpu init(*periodEnd);
        init.put32(season(1) + 208, 43);
        auto change = [shrink](State& state, Word target, unsigned n) {
            const auto result = rankingService(state, target, n);
            if (n == 1) {
                Cpu c(state);
                c.put32(season(1) + 208, 42);
                if (shrink) c.put32(profiles, Word(-15));
            }
            return result;
        };
        auto next = suite.compare(*periodEnd, owner::totals, {.reply = change, .repeat_unobserved = true});
        Cpu out(*next);
        require(out.u32(season(1) + 200) == (shrink ? 1200 : 0) &&
                out.u32(season(2) + 196) == (shrink ? 2196 : 0), "Refresh country scan after callback");
    }
    for (Word count : {2, 30000000}) {
        // The first key fits. The second is unmapped. The large count
        // would wrap if converted straight to a 32-bit byte length.
        auto broken = endPeriod(0x103861e0);
        Cpu c(*broken);
        c.put32(profiles, count - 16);
        c.put32(object + 8, fixture + 0x15000 - 208);
        c.put32(fixture + 0x15000 - 4, 99);
        suite.compare(*broken, owner::totals, {.fault = true, .repeat_unobserved = true});
    }
    auto end = endPeriod(0x103861e0);
    suite.compare(*end, owner::totals, {.reply = rankingService, .change = replace(season(0) + 196, profiles, Word(-15))});
    Cpu e(*end);
    e.put8(nation + 288, 0);
    inspect(end, owner::totals);
    e.put32(nation + 104, Word(-1));
    e.put32(period, 0);
    e.put32(season(0) + 204, Word(-1));
    e.put32(season(1) + 208, Word(-1));
    inspect(end, owner::totals);
    e.put32(region + 8, 16);
    inspect(end, owner::totals);
    e.put32(period + 4, 0);
    inspect(end, owner::totals);
    e.put32(period, nation);
    inspect(end, owner::totals);
    e.put32(period, missing);
    suite.compare(*end, owner::totals, {.reply = rankingService, .fault = true, .repeat_unobserved = true});
}

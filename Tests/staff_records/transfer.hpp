constexpr Word offer = fixture + 0x12500;

auto sale(unsigned exchanges) {
    auto s = eventInput(0x10385aa0);
    Cpu c(*s);
    c.set(4, offer);
    c.put32(toc - 0x7be0, active + 12);
    c.put32(active + 12, people);
    c.put32(offer + 8, 0);
    c.put32(offer + 12, 3);
    c.put8(offer + 17, 11);
    c.put32(offer + 32, 200);
    for (Word i : {3, 4, 5}) {
        c.put32(coach(i), i);
        c.put32(coach(i) + 8, i * 10);
        c.put32(coach(i) + 36, team(i == 3 ? 1 : 0));
        c.put8(coach(i) + 98, 11);
        for (Word j : {0, 4, 8}) {
            c.put32(coach(i) + 40 + j, keys + 32 * i + j);
            c.put32(keys + 32 * i + j + 32, 60 + 4 * i + j);
        }
    }
    c.put32(offer + 4, exchanges ? list : 0);
    c.put16(list, exchanges);
    c.put32(list + 4, items);
    for (Word i = 0; i < exchanges; ++i) {
        c.put32(items + 8 * i, 4 + i);
        c.put8(items + 8 * i + 6, 11 + i);
    }
    return s;
}
Word transferService(State& s, Word target, unsigned i) {
    Cpu c(s);
    if (target == 0x10082f20) {
        require(c.r(3) == contract && c.r(4) == coach(3), "Main player contract");
        return c.u8(contract) ? 0 : contract;
    }
    if (target == 0x10416710) {
        require(c.r(3) == offer && c.r(4) == 1 && !c.r(5) && !c.r(6) && c.r(7) == 1, "Fee with exchange");
        return c.u32(offer + 32);
    }
    if (target == 0x100c7a20) return c.r(3) == 11;
    if (target == 0x103883d0) return rankings(s, target, i);
    if (target == 0x10738e00) {
        require(c.r(3) == list, "Part exchange iteration");
        const auto current = c.u32(list + 12);
        if (current >= items + 8u * c.u16(list)) return 0;
        c.put32(list + 12, current + 8);
        return current;
    }
    return eventService(s, target, i);
}

void saleChecks() {
    auto run = [](auto& s) {
        return suite.compare(*s, owner::transfer, {.reply = transferService, .repeat_unobserved = true});
    };
    auto s = sale(2);
    auto moved = run(s);
    Cpu m(*moved);
    require(m.u32(logRows) == 9, "Both managers and three players");
    for (Word side : {0, 1}) {
        const Word at = season(side);
        require(m.u32(at + side * 40) == 3 && m.u32(at + side * 40 + 24) == 200 &&
                m.u8(at + side * 40 + 28) == 1 && m.u32(at + side * 40 + 32) == 1 &&
                !m.u32(at + side * 40 + 36), "Both records and club zero");
        require(m.u16(at + 166) == 1 + side && m.u16(at + 168) == 2 - side &&
                m.u64(at + 172) == (side ? 90 : 200) && m.u64(at + 180) == (side ? 200 : 90),
                "Consideration flows in both directions");
        const Word main = logged(m, side * 3, coach(side), 100 + side, side);
        require(m.u32(main) == 3 && m.u32(main + 16) == 200 && m.u32(main + 20) == 1, "Main move");
        for (Word i : {0, 1}) {
            const Word extra = logged(m, side * 3 + i + 1, coach(side), 101 - side, side);
            require(m.u32(extra) == 4 + i && !m.u32(extra + 16) && m.u32(extra + 20) == 1, "Exchange player");
        }
    }
    logged(m, 6, coach(3), 102, 1);
    for (Word i : {0, 1}) {
        const auto extra = logged(m, 7 + i, coach(i + 4), 102, 0);
        require(m.u32(extra) == 1 && !m.u32(extra + 4) && m.u32(extra + 12) == 11 + i, "Individual role");
    }
    for (unsigned i = 1; i <= 31; ++i)
        suite.compare(*s, owner::transfer, {.reply = transferService, .stop_at = i});
    suite.compare(*s, owner::transfer, {.reply = transferService, .change = replace(offer + 32, offer + 32, 123456)});
    for (Word mode = 0; mode < 9; ++mode) {
        auto other = sale(0);
        Cpu c(*other);
        if (mode == 0) c.put8(contract, 1);
        if (mode == 1) c.put8(contract + 56, 20);
        if (mode == 2) {
            c.put32(active + 8, 0);
            c.put8(contract, 1);
            c.put32(coach(3) + 36, 0);
        }
        for (Word i : {0, 1}) {
            if (mode == 3) c.put32(team(i) + 144, 0);
            if (mode == 4) c.put8(coach(i) + 107, 5);
            if (mode == 5) c.put32(coach(i) + 36, 0);
            if (mode == 6) c.put8(i ? coach(3) + 98 : offer + 17, 2);
            if (mode == 7) {
                c.put32(season(i) + 40 * i + 24, 200);
                c.put64(season(i) + 172 + 8 * i, 0xffffffffffffff9cull);
            }
        }
        if (mode == 8) {
            c.put32(offer + 32, Word(-201));
            c.put8(contract + 56, 0xfe);
        }
        auto result = run(other);
        Cpu o(*result);
        if (mode == 7) require(o.u64(season(0) + 172) == 100 && !o.u32(season(0)), "Equal record and carry");
        if (mode == 8) require(o.u64(season(1) + 180) == std::uint64_t(-201), "Sign extension of refund");
    }
    auto saleNoBuyer = sale(0);
    Cpu q(*saleNoBuyer);
    // A wrapped buyer calculation yields a null buyer alongside a live seller.
    q.put32(active + 8, 584 * 10);
    q.put32(offer + 8, Word(-10));
    q.put32(contract + 4, 1);
    saleNoBuyer->memory.map(584 * 11, 584);
    q.put32(584 * 11 + 144, coach(1));
    q.put32(584 * 11, 1);
    run(saleNoBuyer);
    for (Word field : {coach(3) + 40, coach(4) + 44, coach(4) + 36, active + 8}) {
        auto broken = sale(2);
        Cpu(*broken).put32(field, missing);
        suite.compare(*broken, owner::transfer, {.reply = transferService, .fault = true, .repeat_unobserved = true});
    }
}

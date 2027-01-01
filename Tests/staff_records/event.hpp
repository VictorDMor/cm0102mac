constexpr Word contract = fixture + 0x11500, active = contract + 0x100, keys = active + 0x100, logRows = keys + 0x100;

auto eventInput(Word root) {
    auto s = standings(root, 2);
    Cpu c(*s);
    c.put32(toc - 0x7b7c, active);
    c.put32(toc - 0x7b78, active + 4);
    c.put32(toc - 0x7be8, active + 8);
    c.put32(active, contract);
    c.put32(active + 4, Word(-1));
    c.put32(active + 8, clubs);
    c.put32(contract + 4, 1);
    c.put32(team(0), 0);
    c.put32(team(1), 1);
    c.put32(person + 36, team(1));
    c.put16(person + 92, 0x8016);
    for (Word i : {0, 4, 8}) {
        c.put32(person + 40 + i, keys + i);
        c.put32(keys + 32 + i, 55 + i);
    }
    dates(c, today, 57, 2000);
    c.put8(today + 4, 1);
    c.set({{4, person}, {5, team(0)}, {6, team(1)}, {7, 0xfa0007d0}, {8, 0x345678fe}});
    RandomPool::reset(c);
    return s;
}

Word eventService(State& s, Word target, unsigned i) {
    Cpu c(s);
    if (target == 0x10715880) {
        require(c.r(3) >= c.sp() + 0x38 && c.r(3) < stack, "Event date");
        dates(c, c.r(3), 10, 1968);
        return c.r(3);
    }
    if (target == 0x10082f20) {
        require(c.r(3) == contract && c.r(4) == person, "Look up the contract on release");
        return c.u8(contract) ? 0 : contract;
    }
    if (target == 0x10388860) {
        Word entry = c.r(5), index = c.u32(logRows), copy = logRows + 4 + index * 64;
        require(c.r(3) == object && entry >= c.sp() + 0x38 && index < 12, "Staff history record");
        c.put32(logRows, index + 1);
        c.put32(copy, c.r(4));
        for (Word j = 0; j < 60; j += 4) c.put32(copy + 4 + j, c.u32(entry + j));
        return index;
    }
    return service(s, target, i);
}

Word logged(Cpu& c, unsigned index, Word recipient, Word code, Word club) {
    const Word note = logRows + 8 + index * 64;
    require(c.u32(logRows) > index && c.u32(note - 4) == recipient && c.u16(note) == 57 &&
            c.u16(note + 2) == 2000 && c.u8(note + 4) == 1 && c.u8(note + 12) == code &&
            c.u32(note + 8) == club, "History date, recipient, kind and club");
    return note + 16;
}

void eventChecks() {
    for (auto [entry, fn, calls] : {
            std::tuple<Word, Rewrite, unsigned>{0x103853d0, owner::teamHonour, 2},
            {0x103859e0, owner::firstCap, 2}, {0x10386360, owner::release, 4}, {0x103864b0, owner::loan, 3}}) {
        const bool release = entry == 0x10386360, cap = entry == 0x103859e0, teamAward = entry == 0x103853d0;
        auto s = eventInput(entry);
        Cpu c(*s);
        auto run = [&] {
            return suite.compare(*s, fn, {.reply = eventService, .repeat_unobserved = true});
        };
        auto stop = [&](unsigned n) {
            for (unsigned i = 1; i <= n; ++i) suite.compare(*s, fn, {.reply = eventService, .stop_at = i});
        };
        auto after = run();
        stop(calls);
        Cpu o(*after);
        if (teamAward) {
            Word data = logged(o, 0, person, 50, 0);
            require(o.u32(data) == 1 && o.u32(data + 4) == 2000 && o.i32(data + 8) == -2, "Team award year");
        } else if (cap) {
            Word data = logged(o, 0, person, 6, 1);
            require(!o.u32(data) && o.u32(data + 4) == 22, "Opponent and age on debut");
        } else {
            Word data = logged(o, 0, coach(1), release ? 104 : 105, 1);
            require(o.u32(data) == 3 && o.u32(data + 4) == 55 && o.u32(data + 12) == 63, "Player name keys");
            logged(o, 1, person, release ? 103 : 106, 1);
            c.put32(team(1) + 144, 0);
            auto single = run();
            Cpu one(*single);
            logged(one, 0, person, release ? 103 : 106, 1);
            require(one.u32(logRows) == 1, "Player only");
        }
        suite.compare(*s, fn, {.reply = eventService, .change = replace(today + 4, today, 0x00010002)});
        if (teamAward) {
            c.set(5, 0);
            auto bare = run();
            Cpu q(*bare);
            logged(q, 0, person, 50, Word(-1));
            c.set(4, 0);
            require(!Cpu(*run()).u8(running), "Missing player");
            stop(4);
            c.set({{4, person}, {6, 0}});
            require(!Cpu(*run()).u8(running), "Missing award");
            c.set(6, missing);
        } else if (cap) {
            c.put32(person + 36, 0);
            auto bare = run();
            Cpu q(*bare);
            logged(q, 0, person, 6, Word(-1));
            c.set(5, missing);
        } else if (release) {
            c.put8(contract, 1);
            auto bare = run();
            Cpu q(*bare);
            logged(q, 0, person, 103, Word(-1));
            require(!q.u32(active + 4), "Missing contract saved");
            c.put8(contract, 0);
            c.put32(active + 8, missing);
        } else c.set(6, 0);
        suite.compare(*s, fn, {.reply = eventService, .fault = true, .repeat_unobserved = true});
        if (entry == 0x103864b0) {
            // A mapped low page shows the unconditional destination read.
            s->memory.map(0, 4);
            c.put32(0, 17);
            auto low = run();
            Cpu q(*low);
            logged(q, 0, person, 106, 17);
        }
    }
}

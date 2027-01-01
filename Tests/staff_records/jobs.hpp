constexpr Word clubNote = federation + 0x100;
Word clubService(State& s, Word target, unsigned i) {
    if (target != 0x10388920) return eventService(s, target, i);
    Cpu c(s);
    require(c.r(3) == object && c.r(4) == team(1), "Club history");
    for (Word j = 0; j < 32; j += 4) c.put32(clubNote + j, c.u32(c.r(5) + j));
    return 0xbeef;
}
struct JobService {
    Word national = 0, result = totals;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x100c7d00: require(c.r(3) == team(1), "Manager's team"); return national;
        case 0x103883d0:
            require(c.r(3) == object && c.r(4) == person && c.r(5) == 1, "Employment record");
            return result;
        case 0x107156f0:
            require(c.r(4) == 13 && c.r(5) == 11 && c.r(6) == 1975 && c.r(7) == Word(-1), "Open spell date");
            dates(c, c.r(3), 346, 1975);
            return c.r(3);
        case 0x10718130: return lookupReply(s, target, i);
        case 0x1049ea00:
            require(c.r(3) == league && c.r(4) <= 1, "Final position index");
            return rows + c.r(4) * 68;
        default: return clubService(s, target, i);
        }
    }
};
auto jobInput() {
    auto s = eventInput(0x10382890);
    Cpu c(*s);
    c.set({{5, team(1)}, {6, 0xc001}});
    c.put32(team(1) + 128, coach(0));
    c.put32(toc - 0x7a9c, stamp);
    dates(c, stamp, 10, 1999);
    for (Word offset : {80, 100, 120}) {
        c.put32(totals + offset, offset);
        dates(c, totals + offset + 4, 2, 2000);
        dates(c, totals + offset + 12, offset == 80 ? 346 : 42, offset == 80 ? 1975 : 2000);
    }
    return s;
}
void jobChecks() {
    auto s = jobInput();
    Cpu c(*s);
    constexpr auto fn = owner::managerChange;
    auto run = [&](Word national = 0, Word result = totals) {
        return suite.compare(*s, fn, {.reply = JobService{national, result}, .repeat_unobserved = true});
    };
    auto stops = [&](unsigned count, Word flag = 0) {
        for (unsigned n = 1; n <= count; ++n) suite.compare(*s, fn, {.reply = JobService{flag}, .stop_at = n});
    };
    auto hired = run();
    Cpu h(*hired);
    require(h.u32(totals + 80) == 1 && h.u16(totals + 84) == 57 && h.u16(totals + 94) == 1975 &&
            h.u8(totals + 188) == 1 && h.u32(totals + 100) == 80 && h.u32(totals + 120) == 120,
            "New manager and previous club spells");
    require(h.u32(logged(h, 0, person, 150, 1)) == 1, "Appointed");
    Word note = logged(h, 1, coach(0), 151, 1);
    require(h.u32(note) == 1 && h.u32(note + 4) == 3 && h.u32(note + 8) == 55, "Chairman's note");
    require(h.u8(clubNote + 8) == 150 && h.u32(clubNote + 12) == 3 && h.u32(clubNote + 28) == 1,
            "Club's appointment");
    stops(13);
    stops(8, 1);
    suite.compare(*s, fn, {.reply = JobService{}, .change = replace(team(1) + 128, team(1) + 128, 0)});
    run(0, 0);
    run(1, 0);
    c.put32(team(1) + 128, 0);
    c.put8(totals + 189, 255);
    for (Word code : {0, 1, 2, 255}) {
        c.set(6, code);
        for (Word flag : {0, 1}) {
            auto other = run(flag);
            Cpu o(*other);
            require(o.u32(logRows) == 1 && o.i32(logged(o, 0, person, 150, 1)) == std::int8_t(code),
                    "Appointment or departure without a chairman");
            require(o.u8(totals + 189) == (flag && code == 1 ? 0 : 255) &&
                    o.u32(totals + 80) == (flag ? 80u : code == 1 ? 1u : Word(-1)), "Job classification");
        }
    }
    for (Word same : {0, 1, 2, 3}) {
        c.put32(totals + 120, same ? 80 : 12);
        dates(c, totals + 124, same == 1 ? 3 : 2, same == 2 ? 1999 : 2000);
        dates(c, totals + 84, 2, 2000);
        run();
    }
    c.put32(totals + 120, 12);
    for (Word duration : {39, 40, 41}) {
        dates(c, totals + 84, 57 - duration, 2000);
        auto after = run();
        Cpu o(*after);
        require(o.u32(totals + 120) == (duration < 40 ? 80 : 12) &&
                o.u32(totals + 100) == (duration > 40 ? 80 : 100), "Strict record comparisons");
    }
    for (Word field : {80, 100, 120}) {
        c.put32(totals + field, Word(-1));
        run();
        c.put32(totals + field, field);
    }
    for (Word year : {2000, 2001}) for (Word day : {56, 57, 58}) {
        dates(c, stamp, day, year);
        run();
    }
    c.put32(person + 44, missing);
    suite.compare(*s, fn, {.reply = JobService{}, .fault = true, .repeat_unobserved = true});
    c.set(4, 0);
    stops(4);
    run();
    c.set(5, 0);
    run();

    auto tableState = eventInput(0x10382d70);
    Cpu tableCpu(*tableState);
    tableCpu.set(4, league);
    tableCpu.put32(league + 4, table);
    tableCpu.put32(table, 77);
    tableCpu.put16(league + 58, -2);
    tableCpu.put32(team(0) + 144, 0);
    constexpr auto standingsFn = owner::leaguePositions;
    auto finish = suite.compare(*tableState, standingsFn, {.reply = JobService{}, .repeat_unobserved = true});
    Cpu done(*finish);
    auto data = logged(done, 0, coach(1), 10, 1);
    require(done.u32(data) == 77 && done.i32(data + 4) == -2 && done.u32(data + 8) == 2, "Rank without renumbering");
    for (unsigned n = 1; n <= 4; ++n)
        suite.compare(*tableState, standingsFn, {.reply = JobService{}, .stop_at = n});
    suite.compare(*tableState, standingsFn, {.reply = JobService{}, .change = replace(rows, league + 62, 0)});
    tableCpu.put16(league + 62, -1);
    suite.compare(*tableState, standingsFn, {.reply = JobService{}});
    tableCpu.put32(league + 4, missing);
    suite.compare(*tableState, standingsFn, {.reply = JobService{}, .fault = true, .repeat_unobserved = true});
}

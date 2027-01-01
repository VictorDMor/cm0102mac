namespace contractsByCountry {
using namespace owner;

void run(Word pc, Rewrite fn, int lead = 1) {
    auto s = input(pc, random);
    Cpu c(*s);
    c.set({{4, clubs}, {5, clubs + 581}, {6, marked}, {7, marked + 2}, {8, marked + 4}, {9, marked + 6}, {10, staff}});
    int month{}, expiry{};
    constexpr Word cutoff = 169;
    const auto answer = [&](State& state, Word target, unsigned i) -> Word {
        Cpu in(state);
        if (target == 0x107156f0) {
            require(i == 1 && in.r(4) == 19 && in.r(5) == 5 && in.r(6) == 1998 && in.r(7) == Word(-1), "Cutoff date");
            in.put16(in.r(3), cutoff);
            in.put16(in.r(3) + 2, 1998);
            return in.r(3);
        }
        if (target == 0x105c49b0) {
            require(i == 2 && in.r(3) == object && in.r(4) == clubs && in.r(10) == staff, "Base contract rule");
            in.put32(in.r(6), 0x51742609);
            return 0x197;
        }
        if (target == 0x10718360) {
            require(in.r(3) == today, "Read month");
            return month;
        }
        require(target == 0x10089e40 && in.r(3) == contracts && in.r(4) == clubs, "Contract query");
        return expiry;
    };
    auto query = [&](int now, int expires, int age = 21, int day = cutoff, int year = 2001) {
        month = now;
        expiry = expires;
        c.put16(today, day);
        c.put16(today + 2, year);
        c.put16(staff + 92, 0x500 | age);
        return suite.runCase(*s, fn, answer);
    };
    for (const auto& [now, end] : {std::pair{0, 10}, {5, 6}, {9, 0}, {10, 1}, {11, 0}, {11, 8}, {0, -1}}) {
        auto result = query(now, end);
        Cpu out(*result);
        const int start = (now + lead) % 12;
        const Word year = 2001 + (now + lead >= 12);
        const bool range = fn == contractMonths<scotland> || fn == contractMonths<brazil> ||
                           fn == contractMonths<finland> || fn == contractMonths<poland> || fn == contractMonths<russia>;
        if (fn == contractMonths<england>) {
            require(out.i8(marked) == start && out.u16(marked + 2) == year &&
                    out.i8(marked + 4) == (start + 3) % 12 && out.u16(marked + 6) == year + (start >= 9),
                    "English three-month limit");
        } else {
            const Word lastYear = start < end ? year : 2002;
            const bool keep = range || (fn == contractMonths<northernIreland> &&
                                        (year < lastYear || (year == lastYear && start <= end)));
            require(out.i8(marked) == (keep ? start : end) && out.u16(marked + 2) == (keep ? year : lastYear) &&
                    out.i8(marked + 4) == end && out.u16(marked + 6) == lastYear, "Contract window " + hex_address(pc));
        }
    }
    if (fn == contractMonths<england>) {
        auto young = query(1, 0, 23, cutoff + 1);
        require(Cpu(*young).u32(marked) == 0x51742609, "Delegate after the cutoff");
        query(1, 0, 24, cutoff + 1);
        query(0, 1, 23, cutoff - 1);
    }
    if (fn == contractMonths<scotland>) {
        query(1, 2, 22);
        query(9, 0, 22);
    }
    if (fn == contractMonths<northernIreland>) query(0, 0, 21, cutoff, 65535);
    auto changed = suite.compare(*s, fn, {.reply = answer, .on_write = replace(marked, today, 2008)});
    require(Cpu(*changed).u16(marked + 2) >= 2008, "Year observed after month write");
    c.set(9, missing);
    suite.compare(*s, fn, {.reply = answer, .fault = true});
}

void check() {
    run(0x106bcd00, contractMonths<australia>);
    run(0x105be1a0, contractMonths<belgium>);
    run(0x105be940, contractMonths<brazil>, 3);
    run(0x106bd030, contractMonths<croatia>);
    run(0x105bed10, contractMonths<england>);
    run(0x106bd280, contractMonths<finland>);
    run(0x105bfba0, contractMonths<france>);
    run(0x105c0780, contractMonths<germany>);
    run(0x106bd810, contractMonths<greece>);
    run(0x105c0ef0, contractMonths<holland>);
    run(0x106bdb50, contractMonths<ireland>);
    run(0x106be220, contractMonths<northernIreland>, 3);
    run(0x106be570, contractMonths<poland>, 3);
    run(0x106be7f0, contractMonths<russia>, 3);
    run(0x105c3490, contractMonths<scotland>);
    run(0x106bec30, contractMonths<turkey>);
    run(0x106befa0, contractMonths<wales>);
}
} // namespace contractsByCountry

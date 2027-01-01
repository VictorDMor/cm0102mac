void monthBounds() {
    auto s = input(0x105c49b0, random);
    Cpu c(*s);
    c.set({{4, clubs}, {6, marked}, {7, marked + 2}, {8, marked + 4}, {9, marked + 6}, {10, staff}});
    c.put16(today + 2, 2001);
    const auto fn = owner::contractMonths;
    for (const auto& [now, expires] : {std::pair{5, 7}, {6, 7}, {10, 5}, {11, 0}, {11, 6}, {0, -1}}) {
        const auto dates = [=](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            if (n == 1) {
                require(target == 0x10718360 && cpu.r(3) == today, "Read the current month");
                return now;
            }
            require(n == 2 && target == 0x10089e40 && cpu.r(3) == contracts && cpu.r(4) == clubs, "Contract month by club");
            return expires;
        };
        auto result = suite.runCase(*s, fn, dates);
        Cpu out(*result);
        const int start = (now + 1) % 12;
        const Word year = now == 11 ? 2002 : 2001;
        require(out.i8(marked) == start && out.u16(marked + 2) == year && out.i8(marked + 4) == expires &&
                out.u16(marked + 6) == (start < expires ? year : 2002), "Contract year boundary");
        if (now == 6) {
            auto changed = suite.compare(*s, fn, {.reply = dates, .on_write = replace(marked + 4, today, 2003)});
            require(Cpu(*changed).u16(marked + 6) == 2004, "Use the live year after querying the contract");
        }
    }
    c.set(9, missing);
    suite.compare(*s, fn, {.reply = [](State&, Word, unsigned n) { return n; }, .fault = true});
}

struct DateValue {
    int day;
    Word year;
    void write(Cpu& c, Word at) const {
        c.put16(at, day);
        c.put16(at + 2, year);
        c.put8(at + 4, year % 4 == 0);
    }
};

// Vary the date service results independently to exercise year ordering
// and both day comparisons even when a nearest-weekday adjustment moves
// a boundary. The world cases below use the real date service.
struct CalendarService {
    DateValue start{100, 2001}, end{220, 2001};
    DateValue tomorrow{151, 2001}, yesterday{149, 2001};

    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        const Word output = c.r(3);
        switch (target) {
        case 0x10715880:
            DateValue{40, 1972}.write(c, output);
            break;
        case 0x107156f0: {
            const bool opening = c.r(4) == 12;
            require((opening || c.r(4) == 24) && c.r(7) == (opening ? Word(-1) : 2u), "Window specification");
            require(c.r(6) == 2001 || (c.r(6) == 2002 && !opening), "Window year");
            const auto value = opening ? start : end;
            DateValue{value.day, value.year + (c.r(6) - 2001)}.write(c, output);
            break;
        }
        case 0x10717890: case 0x10717b20:
            require(c.r(4) == today && c.r(5) == 1, "Adjacent day");
            (target == 0x10717890 ? tomorrow : yesterday).write(c, output);
            break;
        case 0x10718130:
            require(c.r(4) == c.u32(today) && c.r(5) == c.u32(today + 4), "Current date by value");
            c.put16(marked + 16, c.u16(output + 2));
            return 0x12340025;
        default: throw std::runtime_error("Unexpected date service " + hex_address(target));
        }
        return output;
    }
};

void setWindow(Cpu& c, Word at, Word first, Word last) {
    c.put8(at + 2, 0xff);
    c.put8(at + 3, 12);
    c.put8(at + 4, first);
    c.put8(at + 8, 2);
    c.put8(at + 9, 24);
    c.put8(at + 10, last);
}

void query(Word entry, Rewrite fn) {
    auto s = input(entry, random);
    Cpu c(*s);
    const bool one = entry == 0x105c4a70, days = entry == 0x105c5030;
    c.set({{4, today}, {5, one ? windows : marked}});
    DateValue{150, 2001}.write(c, today);
    c.put32(object + 4, windows);
    c.put8(object + 8, 1);
    c.put32(marked, 0x7777);
    for (bool wraps : {true, false}) {
        setWindow(c, windows, wraps ? 10 : 2, 6);
        // A year either side, a day equal to the adjacent date, and
        // the actual day itself, for both inclusive boundaries.
        for (const auto& [begin, finish] : {
                 std::pair{DateValue{100, 2000}, DateValue{200, 2002}}, {{160, 2002}, {100, 2000}},
                 {{150, 2001}, {150, 2001}}, {{151, 2001}, {149, 2001}}, {{100, 2001}, {365, 2000}},
                 {{wraps ? 200 : 100, 2001}, {220, 2001}}, {{wraps ? 200 : 100, 2001}, {145, 2001}},
                 {{wraps ? 200 : 100, 2001}, {120, 2000}}, {{wraps ? 200 : 100, 2001}, {120, 2002}}}) {
            CalendarService dates{begin, finish};
            const bool after = begin.year < 2001 || (begin.year == 2001 && begin.day <= 150);
            const bool before = finish.year > 2001 || (finish.year == 2001 && finish.day >= 150);
            const bool accepted = wraps ? after || before : after && before;
            auto result = suite.runCase(*s, fn, dates);
            Cpu out(*result);
            require(out.r(3) == (days ? (accepted ? 37 : 365) : Word(accepted)), "Inclusive transfer window");
            if (!one && !days) require(out.u32(marked) == (accepted ? windows : 0x7777), "Matched slot");
            if (days && accepted) require(out.u16(marked + 16) == finish.year + !before, "Year of the deadline");
        }
    }
    setWindow(c, windows, 3, 3);
    suite.runCase(*s, fn, CalendarService{});
    suite.compare(*s, fn, {.reply = CalendarService{}, .change = replace(windows + 2, windows + 8, 0x02180700)});
    if (one) {
        c.set(5, missing);
        suite.compare(*s, fn, {.fault = true});
        return;
    }

    c.put8(object + 8, 0xff);
    auto negative = suite.runCase(*s, fn, CalendarService{});
    require(Cpu(*negative).r(3) == (days ? 365u : 0u) && Cpu(*negative).u32(marked) == 0x7777, "Negative count");
    c.put8(object + 8, 0);
    auto empty = suite.runCase(*s, fn, CalendarService{});
    require(Cpu(*empty).r(3) == (days ? 365u : 1u) && (days || !Cpu(*empty).u32(marked)), "Unrestricted");
    if (!days) {
        c.set(5, 0);
        suite.runCase(*s, fn);
        c.put8(object + 8, 1);
        suite.runCase(*s, fn, CalendarService{});
        c.set(5, marked);
    }
    c.put8(object + 8, 2);
    setWindow(c, windows + 12, 10, 1);
    // Identical boundaries reject the first window (AND) and accept
    // the one straddling the year (OR).
    CalendarService late{{100, 2001}, {120, 2001}};
    auto next = suite.runCase(*s, fn, late);
    require(days ? Cpu(*next).u16(marked + 16) == 2002 : Cpu(*next).u32(marked) == windows + 12,
            "Advance by one window");
    if (days) {
        // Deliberately map both ends of the guest address space. With
        // this synthetic stack, the local window output address is zero.
        // Neither of the two guarded stores may clobber its old contents.
        auto wrapped = clone(*s);
        wrapped->memory.map(0xffffc000, 0x4000);
        wrapped->memory.map(0, 0x4000);
        Cpu low(*wrapped);
        low.set(1, 0xb8);
        for (Word count : {0, 1}) {
            low.put8(object + 8, count);
            low.put32(0, windows);
            auto preserved = suite.runCase(*wrapped, fn, CalendarService{});
            require(Cpu(*preserved).u32(0) == windows && Cpu(*preserved).r(3) == 37, "Null window output");
        }
    }
    c.put32(object + 4, missing);
    suite.compare(*s, fn, {.reply = CalendarService{}, .fault = true});
}

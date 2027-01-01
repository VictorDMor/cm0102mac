constexpr Word cellsBase = fixture + 0x2100, manager = fixture + 0x2900, keyCalendar = fixture + 0x3000;
struct Publish {
    // Force a full programme, a year miss, a day miss, or only one of
    // the two occasions. Each state owns its counters and date copies.
    enum Outcome { both, wrongYear, wrongDay, first, second } outcome = both;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        c.put32(output, i);
        switch (target) {
        case 0x107156f0: {
            auto n = c.u32(output + 4) + 1;
            c.put32(output + 4, n);
            const bool other = outcome == wrongDay || (outcome == first && n == 2) || (outcome == second && n == 1);
            require(c.r(6) == c.u16(candidate + 2) && c.r(4) >= 1 && c.r(4) <= 31 && c.r(5) < 12, "Calendar inputs");
            c.put16(c.r(3), c.u16(candidate) + other);
            c.put16(c.r(3) + 2, c.r(6) + (outcome == wrongYear));
            c.put32(c.r(3) + 4, 0x12340000 + n);
            return c.r(3);
        }
        case 0x10191f80:
            require(c.r(3) == nation, "Key nation input");
            return 0x1ff;
        case 0x10442f70:
            require(c.r(3) >= firstAward && c.r(3) < firstAward + 60 * 4, "Rollover award");
            c.put32(output + 8, c.u32(output + 8) + 1);
            c.put32(output + 12, c.r(4));
            break;
        case 0x10444490:
            require(c.r(3) == group && c.r(4) == candidate, "Forward daily update");
            c.put32(output + 16, i);
            break;
        case 0x10444580: case 0x10444c40: case 0x104450c0: case 0x104459a0: case 0x10446040: {
            const auto award = c.r(target == 0x104450c0 ? 6 : 5);
            require(c.r(3) == group && award >= firstAward && award < firstAward + 60 * 4, "Annual award");
            c.put32(output + 20, c.u32(output + 20) + 1);
            break;
        }
        default: throw std::logic_error("Unexpected daily dependency");
        }
        return 0x200u + i;
    }
};

auto dailyInput(Word entry) {
    auto s = input(entry);
    Cpu c(*s);
    c.put8(nation + 0x120, 4);
    c.put16(candidate, 123);
    c.put16(candidate + 2, 2002);
    c.put32(toc - 0x7b44, keyCalendar + 0x4c);
    c.put16(keyCalendar + 22, 123);
    c.put32(toc - 0x7bb4, manager - 4);
    c.put32(manager - 4, manager);
    c.put32(manager + 12, ratings);
    c.put32(manager + 16, ratings + 0x40);
    c.put32(toc - 0x7b80, today);
    c.put16(today + 2, 2001);
    Word cell = cellsBase;
    for (int offset : {
             0x6738, 0x673c, 0x6754, 0x6758, 0x675c, 0x6760, 0x6764, 0x6768, 0x676c, 0x6770, 0x6780, 0x6784,
             0x6790, 0x6794, 0x6798, 0x67a0, 0x67a4, 0x67a8, 0x67ac, 0x67b0, 0x67b4, 0x67b8, 0x67c0, 0x67c4,
             0x67c8, 0x67cc, 0x67d0, 0x67f0, 0x67f4, 0x6808, 0x680c, 0x683c, 0x6874, 0x6930, 0x6968, 0x6b30,
             0x6b34, 0x6b40, 0x6b4c, 0x6b50, 0x6b58, 0x6b5c, 0x6b64, 0x6b6c, 0x6b70, 0x6b78, 0x6b7c, 0x6b80,
             0x6b88, 0x7488, 0x7504, 0x750c, 0x7510, 0x7514, 0x7a00, 0x7a14, 0x7a1c, 0x7a28, 0x7af4, 0x7b70,
             0x698c, 0x699c, 0x69b0, 0x69b4, 0x69fc, 0x6a0c, 0x6a10, 0x6a20, 0x6a40, 0x6a44, 0x6a48, 0x6a4c,
             0x6a50, 0x6a74, 0x6a78, 0x6ac8, 0x6acc, 0x6ae8, 0x7574, 0x7578, 0x758c, 0x7594, 0x7598, 0x75b0,
             0x7a44, 0x7b58}) {
        c.put32(toc - offset, cell);
        c.put32(cell, 0x50000 + offset);
        cell += 4;
    }
    for (Word slot = 0; slot < 60; ++slot) c.put32(awards + 4 * slot, firstAward + 4 * slot);
    return s;
}

void daily(Word entry, Rewrite fn, Word first, Word second = 0, Word advances = 0) {
    auto s = dailyInput(entry);
    Cpu c(*s);
    auto all = suite.compare(*s, fn, {.reply = Publish{}, .repeat_unobserved = true});
    Cpu result(*all);
    const auto callsMade = result.u32(output);
    require(callsMade == result.u32(output + 16) && result.u32(output + 20) == first + second
            && result.u32(output + 8) == advances, "Daily totals " + hex_address(entry));
    for (Word i = 1; i <= callsMade; ++i) suite.compare(*s, fn, {.reply = Publish{}, .stop_at = i});
    if (!first) {
        c.set_lr(return_sentinel + 4);
        suite.compare(*s, fn, {.reply = Publish{}, .change = replace(stack + 8, stack + 8, return_sentinel)});
        c.set(1, missing);
        suite.compare(*s, fn, {.fault = true});
        return;
    }
    for (auto miss : {Publish::wrongYear, Publish::wrongDay, Publish::first, Publish::second}) {
        if (!second && miss >= Publish::first) continue;
        auto few = suite.compare(*s, fn, {.reply = Publish{miss}, .repeat_unobserved = true});
        require(Cpu(*few).u32(output + 20) == (miss == Publish::first ? first : miss == Publish::second ? second : 0),
                "Only prizes for this date");
    }
    if (advances) {
        const bool nextYear = entry == 0x10447770 || entry == 0x106af6c0;
        require(result.u32(output + 12) == (nextYear ? 2003u : 2002u), "Rollover year");
        c.put16(keyCalendar + 22, 124);
        auto noRollover = suite.compare(*s, fn, {.reply = Publish{}});
        require(!Cpu(*noRollover).u32(output + 8), "Different rollover day");
        c.put16(keyCalendar + 22, 123);
        c.put16(candidate + 2, 65535);
        auto last = suite.compare(*s, fn, {.reply = Publish{}});
        require(Cpu(*last).u32(output + 12) == (nextYear ? 0u : 65535u), "Rollover wrap");
        c.put16(candidate + 2, 2002);
    }
    if (entry == 0x1043df40 || entry == 0x10441bc0) {
        c.put8(nation + 0x120, 0xfb);
        suite.compare(*s, fn, {.reply = Publish{}});
    }
    c.put32(group + 4, missing);
    suite.compare(*s, fn, {.reply = Publish{}, .change = replace(candidate + 2, group + 4, awards)});
    suite.compare(*s, fn, {.reply = Publish{}, .fault = true});
}

void publishChecks() {
    daily(0x10435b20, owner::publishArgentina, 0);
    daily(0x1043a520, owner::publishBelgium, 1, 7);
    daily(0x1043be20, owner::publishBrazil, 36, 8);
    daily(0x1043ce70, owner::publishDenmark, 1, 6);
    daily(0x1043df40, owner::publishEngland, 7, 5, 15);
    daily(0x1043ee70, owner::publishFrance, 4, 14);
    daily(0x1043fac0, owner::publishGermany, 10, 0, 2);
    daily(0x10440320, owner::publishHolland, 2, 6);
    daily(0x10441bc0, owner::publishItaly, 33);
    daily(0x10442740, owner::publishJapan, 6);
    daily(0x10447770, owner::publishNorway, 5, 0, 4);
    daily(0x104480f0, owner::publishPortugal, 10);
    daily(0x10448f90, owner::publishScotland, 11, 0, 12);
    daily(0x10449bb0, owner::publishSpain, 6);
    daily(0x1044a330, owner::publishSweden, 8);
    daily(0x1044c5b0, owner::publishUsa, 6, 0, 1);
    daily(0x106ae5a0, owner::publishAustralia, 5, 0, 3);
    daily(0x106aed10, owner::publishCroatia, 6);
    daily(0x106af6c0, owner::publishFinland, 8, 0, 4);
    daily(0x106aff50, owner::publishGreece, 8);
    daily(0x106b0ab0, owner::publishIreland, 13, 0, 3);
    daily(0x106b1640, owner::publishNorthernIreland, 9, 0, 2);
    daily(0x106b2060, owner::publishOldFinland, 8, 0, 1);
    daily(0x106b2950, owner::publishOldFrance, 4, 8);
    daily(0x106b3b60, owner::publishOldIreland, 13, 0, 2);
    daily(0x106b44c0, owner::publishPoland, 6, 0, 2);
    daily(0x106b4c40, owner::publishRussia, 3);
    daily(0x106b52a0, owner::publishTurkey, 4);
    daily(0x106b58d0, owner::publishWales, 4, 0, 1);
}

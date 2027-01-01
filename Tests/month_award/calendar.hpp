struct Season {
    Word month, year, endMonth, endYear, count;
};

auto season(Season dates, Word file) {
    auto s = input(0x10442920);
    Cpu c(*s);
    c.set(10, dates.month);
    c.put32(stack + 0x38, dates.year);
    c.put32(stack + 0x3c, dates.endMonth);
    c.put32(stack + 0x40, dates.endYear);
    c.put32(stack + 0x44, file);
    c.put32(stack + 0x48, 0x11223344);
    return s;
}

void lifetime() {
    for (const auto dates : {Season{0, 2001, 11, 2001, 12}, Season{7, 2001, 4, 2002, 10},
                             Season{11, 2001, 0, 2002, 2}, Season{5, 2001, 2, 2001, 1},
                             Season{8, 2002, 1, 2000, 1}, Season{10, 2001, 9, 2005, 12},
                             Season{4, 2001, 4, 2001, 1}, Season{11, 65535, 0, 0, 2}})
        for (Word file : {0u, stream}) for (Word receiver : {award, second}) {
            auto s = season(dates, file);
            const Reply service = [=](State& state, Word target, unsigned i) -> Word {
                Cpu a(state);
                if (i == 1) {
                    require(target == 0x10435ba0 && a.r(3) == award && a.r(10) == file &&
                            a.u32(a.sp() + 0x38) == 0x44, "Base arguments");
                    a.put32(stack + 0x18, receiver);
                } else require(i == 2 && file && target == 0x10442ae0 && a.r(3) == receiver && a.r(4) == stream,
                               "Award archive after creation");
                return 0;
            };
            auto after = suite.compare(*s, owner::construct, {.reply = service, .repeat_unobserved = true});
            Cpu a(*after);
            require(a.r(3) == receiver && a.u32(receiver) == vtable && a.u8(receiver + 4) == 2 &&
                        a.u8(receiver + 0xb0) == dates.count, "Calendar size and receiver");
            for (Word i = 0; i < dates.count; ++i) {
                const auto row = receiver + 0x20 + 12 * i;
                require(a.u32(row) == Word(-1) && a.u32(row + 4) == Word(-1) &&
                            a.u8(row + 8) == (dates.month + i) % 12 && a.u8(row + 9) == (receiver == award ? 0x57 : 0) &&
                            a.u16(row + 10) == std::uint16_t(dates.year + (dates.month + i) / 12), "Calendar row");
            }
            if (file && dates.count == 10 && receiver == second)
                for (unsigned i : {1u, 2u}) suite.compare(*s, owner::construct, {.reply = service, .stop_at = i});
        }

    for (Word object : {0u, award}) for (Word deletion : {0u, 1u, 0xffffu, 0x10000u, 0xffff0001u}) {
        auto s = input(0x10442a80);
        Cpu(*s).set({{3, object}, {4, deletion}});
        const Reply service = [](State& state, Word target, unsigned i) -> Word {
            Cpu c(state);
            require(c.r(3) == award && c.u32(award) == vtable, "Monthly vtable before base destruction");
            require(i == 1 ? target == 0x10435c00 && c.r(4) == 0 : target == 0x107735a0, "Destruction order");
            return 0;
        };
        auto after = suite.compare(*s, owner::destroy, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == object, "Return destroyed object");
        if (object && deletion == 1)
            for (unsigned i : {1u, 2u}) suite.compare(*s, owner::destroy, {.reply = service, .stop_at = i});
    }
}

void rollover() {
    for (int n : {-128, -1, 0, 1, 4, 12, 13}) for (Word year : {0u, 2000u, 2001u, 2002u, 2005u, 0xfeed07d1u}) {
        auto s = input(0x10442f70);
        Cpu c(*s);
        c.set(4, year);
        c.put8(award + 0xb0, n);
        c.put32(award + 0xb4, 0x12345678);
        c.put32(award + 0xb8, 0xabcd0100);
        c.put32(award + 0xbc, 0x87654321);
        auto after = suite.compare(*s, owner::advanceYear, {.repeat_unobserved = true});
        Cpu a(*after);
        const bool pastEnd = n == 13 && std::uint16_t(year) != 2001;
        require(a.u32(award + 0xb4) == (pastEnd ? Word(-1) : 0x12345678u) &&
                    a.u32(award + 0xb8) == (pastEnd ? 0xabcd0101u : 0xabcd0100u) &&
                    a.u32(award + 0xbc) == 0x87654321 && a.i8(award + 0xb0) == (pastEnd ? -1 : n),
                "A thirteenth row overwrites the count, then stops");
        for (int i = 0; i < 12; ++i) {
            const auto row = award + 0x20 + 12 * i;
            const bool advance = i < n && std::uint16_t(year) != 2001;
            require(a.u16(row + 10) == (advance ? 2002 : 2001) && a.u32(row) == (advance ? Word(-1) : 3) &&
                        a.u32(row + 4) == (advance ? Word(-1) : 4), "Unequal years advance only once");
        }
    }
}

enum class Failure { none, count, allocation, rows, month, year };
constexpr Word title = fixture + 0x800, description = fixture + 0xa00;

void archives() {
    for (bool writing : {false, true})
        for (Word count : {0u, 1u, 3u, 300u, 0x40000001u, 0xffffffffu})
            for (auto fail : {Failure::none, Failure::count, Failure::allocation, Failure::rows,
                              Failure::month, Failure::year}) {
                if ((!count && (fail == Failure::allocation || fail == Failure::rows)) ||
                    (writing && fail == Failure::allocation)) continue;
                auto s = input(writing ? 0x10443c20 : 0x10443910);
                Cpu c(*s);
                c.put32(toc - 0x79e0, description);
                c.put32(toc - 0x79dc, title);
                c.put32(table, writing ? rows : 0);
                c.put32(table + 4, writing ? count : 0);
                c.put32(table + 8, writing ? 300 : 0);
                const Reply io = [=](State& state, Word target, unsigned) -> Word {
                    Cpu a(state);
                    if (target == (writing ? 0x10747cc0u : 0x10747a80u)) {
                        require(a.r(6) == stream, "Monthly archive member");
                        const auto address = a.r(3);
                        if (address == table + 4) {
                            require(a.r(4) == 4 && a.r(5) == 1, "Row count");
                            if (!writing) a.put32(address, count);
                            return fail != Failure::count;
                        }
                        if (address == rows) {
                            require(count && a.r(4) == 12 && a.r(5) == count, "Monthly rows");
                            if (!writing) a.put32(rows, 0x13275968);
                            return fail == Failure::rows ? count - 1 : count;
                        }
                        require(a.r(5) == 1, "Month or year");
                        if (address == table + 12) {
                            require(a.r(4) == 1, "Month byte");
                            if (!writing && fail != Failure::month) a.put8(address, 11);
                            return fail != Failure::month;
                        }
                        require(address == table + 14 && a.r(4) == 2, "Year halfword");
                        if (!writing && fail != Failure::year) a.put16(address, 2003);
                        return fail != Failure::year;
                    }
                    if (target == 0x10775130) {
                        require(!writing && count && a.r(3) == count * 12, "Allocate monthly history");
                        return fail == Failure::allocation ? 0 : rows;
                    }
                    require(fail != Failure::none, "Unexpected archive failure");
                    if (target == 0x10739890) {
                        require(a.r(3) == pool && !a.r(4) && !a.r(5), "Name of monthly source");
                        a.put32(a.r(6), 0x41424300);
                        a.put32(a.r(7), 0x44450000);
                    } else if (target == 0x1077b720) {
                        require(a.r(3) == message && a.r(4) == pool + (writing ? 0x332 : 0x12), "Diagnostic format");
                        a.put8(message, 42);
                    } else if (target == 0x10727890) {
                        require(!writing && (a.r(3) == title || a.r(3) == description), "Localized read error");
                        if (a.r(3) == description) require(a.r(5) == message, "Failure detail");
                        a.put32(a.r(3), a.r(4));
                    } else if (target == 0x10769b60) {
                        require(a.r(3) == (writing ? pool + 0x33f : title) && a.r(4) == (writing ? message : description)
                                && !a.r(5), "Monthly alert");
                        a.put32(toc - 0x7bac, running + 1);
                    } else require(target == 0x10768810, "Unexpected archive service");
                    return 0x73456452;
                };
                const auto body = writing ? owner::save : owner::load;
                auto after = suite.compare(*s, body, {.reply = io, .repeat_unobserved = true});
                Cpu a(*after);
                const bool ok = fail == Failure::none;
                require(a.u8(running) == (!writing || ok) && a.r(3) == (ok ? 1u : writing ? 0x73456452u : 0u),
                        "Only write errors clear the captured flag");
                require(a.u8(table + 13) == 0x57, "Unserialized byte");
                if (!writing) {
                    const bool allocated = count && fail != Failure::count && fail != Failure::allocation;
                    require(a.u32(table) == (allocated ? rows : 0) && a.u32(table + 4) == count &&
                            a.u32(table + 8) == (fail == Failure::count ? 0 : count), "Partial monthly load");
                    require(a.u8(table + 12) == (ok || fail == Failure::year ? 11 : 6) &&
                            a.u16(table + 14) == (ok ? 2003 : 2001), "Monthly suffix");
                }
                if (count == 3 && fail == Failure::year)
                    for (unsigned stop = 1; stop <= (writing ? 8u : 11u); ++stop)
                        suite.compare(*s, body, {.reply = io, .stop_at = stop});
            }
}

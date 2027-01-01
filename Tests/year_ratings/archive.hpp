enum class Failure { none, count, allocation, rows };

void archives() {
    for (bool writing : {false, true})
        for (Word count : {0u, 1u, 3u, 400u, 0x20000001u, 0xffffffffu})
            for (auto fail : {Failure::none, Failure::count, Failure::allocation, Failure::rows}) {
                if ((!count && (fail == Failure::allocation || fail == Failure::rows)) ||
                    (writing && fail == Failure::allocation))
                    continue;
                auto source = input(writing ? 0x1044e480 : 0x1044e2d0);
                Cpu c(*source);
                c.put32(table, writing ? rows : 0);
                c.put32(table + 4, writing ? count : 0);
                c.put32(table + 8, writing ? 400 : 0);
                const Reply io = [=](State& s, Word target, unsigned n) -> Word {
                    Cpu a(s);
                    if (target == (writing ? 0x10747cc0u : 0x10747a80u)) {
                        require(a.r(6) == stream, "Annual history stream");
                        if (n == 1) {
                            require(a.r(3) == table + 4 && a.r(4) == 4 && a.r(5) == 1, "One count word");
                            if (!writing) a.put32(a.r(3), count);
                            return fail == Failure::count ? 0 : 1;
                        }
                        require(a.r(3) == rows && a.r(4) == 24 && a.r(5) == count, "All live records with padding");
                        // Model very large requests by recording their size. No host allocation.
                        if (!writing && count <= 400) {
                            a.put32(rows, 999);
                            a.put8(rows + 24 * count - 1, 0xed);
                        }
                        return fail == Failure::rows ? count - 1 : count;
                    }
                    if (target == 0x10775130) {
                        require(!writing && a.r(3) == 24 * count, "Serialized size with 32-bit wrap");
                        return fail == Failure::allocation ? 0 : rows;
                    }
                    if (target == 0x10739890) {
                        require(a.r(3) == pool && !a.r(4) && !a.r(5), "Year rating source name");
                        a.put32(a.r(6), 0xaabbccdd);
                        a.put32(a.r(7), 0x01234567);
                    } else if (target == 0x1077b720) {
                        const Word line = fail == Failure::count ? (writing ? 134 : 96) :
                                          fail == Failure::allocation ? 108 : writing ? 143 : 115;
                        require(a.r(8) == line && a.r(3) == message && a.r(4) == pool + 17, "Annual error line");
                        a.put32(a.r(3), line);
                    } else if (target == 0x10769b60) {
                        require(a.r(3) == pool + 30 && a.r(4) == message && !a.r(5), "Annual alert");
                        a.put32(toc - 0x7bac, running + 4);
                    } else require(target == 0x10768810, "Unexpected annual archive service");
                    return 0x73456452;
                };
                const auto body = writing ? owner::save : owner::load;
                auto result = suite.compare(*source, body, {.reply = io, .repeat_unobserved = true});
                Cpu a(*result);
                const auto failed = fail != Failure::none;
                require(a.u8(running) == !failed, "Captured running flag");
                const Word returned = writing ? (failed ? 0x73456452 : count ? count : 1) : !failed;
                require(a.r(3) == returned, "Annual archive result");
                if (!writing && fail != Failure::count) {
                    require(a.u32(table + 4) == count && a.u32(table + 8) == count, "Immediate count publication");
                    require(a.u32(table) == (count && fail != Failure::allocation ? rows : 0), "Partial load owns rows");
                }
                if (count == 3 && fail == Failure::rows)
                    for (unsigned i = 1; i <= (writing ? 6u : 7u); ++i)
                        suite.compare(*source, body, {.reply = io, .stop_at = i});
            }
}

constexpr Word records = fixture + 0xd00, squad = fixture + 0x1000;
constexpr Word firstAward = fixture + 0x1800;
void monthly(Word entry, Rewrite fn, unsigned managers, unsigned players, unsigned selectors = 0) {
    auto s = input(entry);
    Cpu c(*s);
    c.put32(toc - 0x7b48, records - 4);
    c.put32(records - 4, records);
    c.put16(records + 20, 0x1381);
    c.put16(records + 22, 2002);
    c.put32(group + 12, ratings);
    c.put8(ratings + 12, 11);
    c.put16(ratings + 14, 2001);
    c.put32(toc - 0x7be0, squad - 4);
    c.put32(squad - 4, squad);
    c.put32(squad + 0x70 + 0x24, competition);
    c.put32(candidate, 1);
    c.put32(candidate + 0x24, competition);
    c.put8(nation + 0x120, 4);
    for (unsigned i = 0; i != 32; ++i) c.put32(awards + i * 4, firstAward + i * 4);
    Word cell = squad + 0x200;
    for (auto offset : {0x67a0, 0x67a4, 0x67a8, 0x67ac, 0x6874, 0x6894, 0x6898, 0x67c0, 0x67c4, 0x67c8, 0x67cc,
                        0x7a44, 0x698c, 0x699c, 0x69b0, 0x69b4, 0x6a4c, 0x6a50, 0x7b58, 0x69fc, 0x6acc, 0x6ac8, 0x6ae8}) {
        c.put32(toc - offset, cell);
        c.put32(cell, offset);
        cell += 4;
    }
    auto service = [=](bool winner) -> Reply {
        return [=](State& state, Word target, unsigned i) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x103889e0:
                require(cpu.r(3) == records, "Manager records");
                return winner ? candidate : 0;
            case 0x10444180:
                require(cpu.r(3) == ratings && (cpu.r(5) == Word(-1) || cpu.r(5) == 21), "Player selection age");
                return winner ? candidate : 0;
            case 0x10442d60:
                require(cpu.r(4) == ratings && (cpu.r(5) == Word(-1) || cpu.r(5) == (entry == 0x106ae7a0 ? 21u : 20u)), "Monthly age");
                break;
            case 0x10442e10:
                require(cpu.r(4) == 1, "Winner identity");
                if (i <= 2 * managers + (entry == 0x106b0e10)) {
                    require(cpu.r(5) == 14 && cpu.r(6) == Word(-127) && cpu.r(7) == 2002, "Manager club and month");
                } else {
                    require(cpu.r(5) == (cpu.u32(squad + 0x70 + 0x24) ? 14u : 0u)
                            && cpu.r(6) == 11 && cpu.r(7) == 2001, "Player club and month");
                }
                break;
            default: throw std::logic_error("Unexpected monthly dependency");
            }
            const auto slot = (cpu.r(3) - firstAward) / 4;
            require(slot < 32, "Monthly award slot");
            cpu.put32(output, cpu.u32(output) | (1u << slot));
            return i;
        };
    };
    const auto reply = service(true);
    auto result = suite.compare(*s, fn, {.reply = reply, .repeat_unobserved = true});
    require(unsigned(std::popcount(Cpu(*result).u32(output))) == managers + players + selectors, "Monthly total");
    for (unsigned i = 1; i <= 2 * (managers + selectors) + players; ++i)
        suite.compare(*s, fn, {.reply = reply, .stop_at = i});
    if (managers || selectors) {
        auto none = suite.compare(*s, fn, {.reply = service(false), .repeat_unobserved = true});
        require(unsigned(std::popcount(Cpu(*none).u32(output))) == players, "No nominations");
    }
    if (selectors) {
        c.put32(squad + 0x70 + 0x24, 0);
        suite.compare(*s, fn, {.reply = reply});
        c.put32(squad + 0x70 + 0x24, competition);
    }
    if (entry == 0x106b4da0) {
        c.put8(ratings + 12, 5);
        auto skipped = suite.compare(*s, fn);
        require(Cpu(*skipped).u32(output) == 0, "Russian month 5");
        c.put8(ratings + 12, 11);
    }
    if (entry == 0x1043e2d0) {
        c.put8(nation + 0x120, 0xfb);
        auto shortList = suite.compare(*s, fn, {.reply = reply});
        require(std::popcount(Cpu(*shortList).u32(output)) == 12, "England with four divisions");
    }
    c.put32(group + 4, missing);
    const auto trigger = managers && entry != 0x106b0e10 ? records - 4 : group + 4;
    suite.compare(*s, fn, {.reply = reply, .change = replace(trigger, group + 4, awards)});
    suite.compare(*s, fn, {.reply = reply, .fault = true});
}

void monthChecks() {
    monthly(0x1043e2d0, owner::monthEngland, 5, 10);
    monthly(0x1043fda0, owner::monthGermany, 0, 2);
    monthly(0x104479c0, owner::monthNorway, 2, 2);
    monthly(0x10449280, owner::monthScotland, 4, 0, 8);
    monthly(0x1044c7a0, owner::monthUsa, 0, 1);
    monthly(0x106ae7a0, owner::monthAustralia, 1, 2);
    monthly(0x106af940, owner::monthFinland, 2, 2);
    monthly(0x106b0e10, owner::monthIreland, 2, 1);
    monthly(0x106b1900, owner::monthNorthernIreland, 2, 0);
    monthly(0x106b2290, owner::monthOldFinland, 0, 1);
    monthly(0x106b3eb0, owner::monthOldIreland, 2, 0);
    monthly(0x106b46d0, owner::monthPoland, 2, 0);
    monthly(0x106b4da0, owner::monthRussia, 0, 0, 2);
    monthly(0x106b5a70, owner::monthWales, 1, 0);
}

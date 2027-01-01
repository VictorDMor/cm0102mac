constexpr Word results = fixture + 0x2300, factors = fixture + 0x2400, people = fixture + 0x3000,
               teams = fixture + 0x4000, cells = fixture + 0x6000, records = fixture + 0x6100,
               prize = fixture + 0x6200, league = fixture + 0x6300;

auto podium(Word entry, Word present, Word attached, int base, int extra, Word announce) {
    auto s = input(entry);
    Cpu c(*s);
    c.put32(toc - 0x49ec, factors);
    c.put_f64(factors, .75);
    c.put_f64(factors + 8, .5);
    c.put_f64(factors + 16, 4503601774854144.);
    c.put32(toc - 0x7bb4, cells);
    c.put32(toc - 0x7be0, cells + 4);
    c.put32(toc - 0x7be8, cells + 8);
    c.put32(toc - 0x7b48, cells + 12);
    c.put32(cells, manager);
    c.put32(cells + 4, people);
    c.put32(cells + 8, teams);
    c.put32(cells + 12, records);
    c.put32(award + 8, prize);
    c.put32(award + 12, league);
    c.put32(award + 16, 51);
    c.put32(award + 20, 71);
    c.put16(award + 24, base);
    c.put16(award + 26, extra);
    c.put8(award + 28, 254);
    c.put8(award + 32, 252);
    c.put16(results, 2002);
    c.set({{4, results}, {5, announce}});
    for (Word i = 0; i < 3; ++i) {
        const Word row = results + i * 24;
        for (Word j = 1; j <= 3; ++j) c.put32(row + j * 4, i * 10 + j);
        c.put32(row + 16, (present >> i) & 1 ? i + 1 : Word(-1));
        c.put32(row + 20, 0x64656667);
        c.put32(row + 24, (attached >> i) & 1 ? i + 4 : Word(-1));
    }
    return s;
}

void placements() {
    for (Word present = 0; present <= 7; ++present) for (Word attached : {0u, 2u, 5u, 7u})
        for (Word news : {0u, 1u, 0x100u, 0xffu}) for (int base : {-32768, -7, 0, 5001, 32767}) {
            const int extra = base == 0 ? 1503 : -17;
            auto s = podium(0x1044cf90, present, attached, base, extra, news);
            const Reply service = [=](State& state, Word target, unsigned n) -> Word {
                Cpu c(state);
                if (n == 1) {
                    require(target == 0x104370f0 && c.r(3) == manager && c.r(4) == results &&
                                c.r(5) == award + 40 && c.r(6) == award + 44, "Append annual row before publication");
                    c.put32(award + 40, 77);
                    return 0;
                }
                if (target == 0x1044d250) {
                    require(n == 2 && (news & 255) && c.r(3) == award && c.r(4) == results, "Annual item");
                    c.put32(second + 8, 1);
                    return 0;
                }
                const bool adjustment = target == 0x10435c50;
                const Word rank = adjustment ? (c.r(3) - people) / 112 : c.r(9);
                require(rank && rank <= 3, "Podium rank");
                const Word bit = 1u << (rank - 1);
                const Word team = (attached & bit) ? teams + (rank + 3) * 584 : 0;
                require((present & bit) && c.r(adjustment ? 4 : 5) == team, "Only placed players, club optional");
                if (adjustment) {
                    const int quarters = 5 - int(rank);
                    require(c.r(5) == Word(base * quarters / 4) && c.r(6) == Word(extra * quarters / 4) &&
                                c.r(7) == 254, "Truncated rank adjustment");
                    c.put32(second, c.u32(second) | bit);
                } else {
                    require(target == 0x10384950 && c.r(3) == records && c.r(4) == people + rank * 112 &&
                                c.r(6) == prize && c.r(7) == 2002 && c.r(8) == 252 && (c.u32(second) & bit),
                            "Staff history follows the adjustment");
                    c.put32(second + 4, c.u32(second + 4) | bit);
                }
                return 19;
            };
            auto after = suite.compare(*s, owner::registerResults, {.reply = service, .repeat_unobserved = true});
            Cpu c(*after);
            require(c.u32(second) == present && c.u32(second + 4) == present && c.u32(award + 40) == 77 &&
                        c.u32(second + 8) == bool(news & 255), "Announce flag leaves adjustments and records intact");
            if (news == 1 && base == 5001 && present == 7 && attached == 7)
                for (unsigned i = 1; i <= 8; ++i)
                    suite.compare(*s, owner::registerResults, {.reply = service, .stop_at = i});
        }

    const Reply service = [](State&, Word, unsigned) -> Word { return 0; };
    for (Word place = 0; place < 3; ++place) {
        auto s = podium(0x1044cf90, 1u << place, 7, 5001, 17, 0);
        Cpu(*s).put32(cells + 4, 0u - (place + 1) * 112);
        const Reply nullPerson = [](State& state, Word target, unsigned i) -> Word {
            require(i == 1 || (target == 0x10384950 && !Cpu(state).r(4)), "No adjustment for a null person");
            return 0;
        };
        suite.compare(*s, owner::registerResults, {.reply = nullPerson, .repeat_unobserved = true});
    }
    for (Word present : {2u, 4u}) {
        auto s = podium(0x1044cf90, present, 7, 5001, 17, 0);
        s->wr<1>(1308, 1);
        suite.compare(*s, owner::registerResults, {.reply = service, .trap = Trap::inexact});
        s->wr<1>(1308, 0);
        s->wr<1>(1304, 1);
        Cpu(*s).put_f64(factors + (present == 2 ? 0 : 8), 1e12);
        suite.compare(*s, owner::registerResults, {.reply = service, .trap = Trap::invalid});
    }
}

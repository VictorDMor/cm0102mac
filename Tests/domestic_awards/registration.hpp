constexpr Word created = fixture + 0x2000, count = output + 12, deleted = output + 16,
               calls = output + 20, today = fixture + 0x3800;

// Test doubles for allocations, destruction of old awards, reporting
// and the three concrete constructors. Keep counters in the cloned RAM.
struct Register {
    unsigned omit = 0;
    Word operator()(State& state, Word target, unsigned i) const {
        Cpu c(state);
        c.put32(calls, i);
        switch (target) {
        case 0x10775130:
            require(c.r(3) == 4u * c.u16(group + 8), "Award pointer count");
            return omit == 999 ? 0 : awards;
        case 0x10773520: {
            const auto n = c.u32(count) + 1;
            c.put32(count, n);
            if (omit == n) return 0;
            return created + n * 32;
        }
        case 0x10442920:
        case 0x1044a5d0:
        case 0x1044cad0: {
            require(c.r(3) == created + 32 * c.u32(count), "Construct last allocation");
            c.put32(c.r(3), vtable);
            c.put32(c.r(3) + 4, c.r(4));
            c.put32(c.r(3) + 8, c.r(5));
            c.put32(c.r(3) + 12, c.r(6));
            c.put32(c.r(3) + 16, c.r(9));
            c.put32(c.r(3) + 20, c.u32(c.sp() + (target == 0x10442920 ? 0x44 : target == 0x1044a5d0 ? 0x3c : 0x40)));
            return 0x88;
        }
        case 0x10781320:
            require(c.r(4) == 1 && c.r(12) == vtable + 64, "Discard converted annual award");
            c.put32(deleted, c.u32(deleted) + 1);
            c.put32(c.sp() + 20, toc);
            c.set(2, 0);
            return 0;
        case 0x10775550: return c.r(3);
        case 0x10739890:
        case 0x10768810:
        case 0x1077b720:
        case 0x10769b60: return 17;
        default: throw std::runtime_error("Unexpected award registration");
        }
    }
};

auto registerInput(Word root) {
    auto s = input(root);
    Cpu c(*s);
    for (Word i = 0; i < 0x4000; i += 4) {
        const Word cell = fixture + 0x1400 + (i & 0x7fc);
        c.put32(toc - 0x8000 + i, cell);
        c.put32(cell, 23 + i);
    }
    c.set(4, file);
    c.put32(toc - 0x7b74, version);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7bac, ready);
    c.put8(ready, 1);
    c.put32(vtable + 8, vtable + 64);
    c.put32(group + 24, 11);
    c.put8(nation + 0x120, 4);
    c.put16(today + 2, 65535);
    c.put32(version, 0x3e009);
    return s;
}

void registration(Word entry, Rewrite fn, unsigned regular, unsigned expanded,
                  std::span<const owner::AwardSpec> specs) {
    auto s = registerInput(entry);
    Cpu c(*s);
    const auto interrupt = [&](unsigned n) {
        for (unsigned i = 1; i <= n; ++i)
            suite.compare(*s, fn, {.reply = Register{}, .stop_at = i});
    };
    auto all = suite.compare(*s, fn, {.reply = Register{}, .repeat_unobserved = true});
    Cpu result(*all);
    require(result.u32(count) == expanded && result.u16(group + 8) == expanded, "Expanded award array");
    interrupt(result.u32(calls));
    auto failure = suite.compare(*s, fn, {.reply = Register{999}, .repeat_unobserved = true});
    require(!Cpu(*failure).u8(ready) && !Cpu(*failure).u32(group + 4), "Null award array");
    for (unsigned i = 2; i <= 5; ++i)
        suite.compare(*s, fn, {.reply = Register{999}, .stop_at = i});
    for (unsigned omit = 0; omit <= expanded; ++omit) {
        auto check = suite.compare(*s, fn, {.reply = Register{omit}});
        Cpu out(*check);
        Word ordinal = 0;
        for (Word i = 0; i < expanded; ++i) {
            const Word ptr = out.u32(awards + i * 4);
            if (i + 1 == omit) require(!ptr, "Failed allocation leaves a hole");
            else require(ptr == created + (i + 1) * 32 && out.u32(ptr + 8) == ordinal++, "Compact internal IDs");
        }
    }
    auto live = suite.compare(*s, fn, {.reply = Register{}, .change = replace(group + 24, group + 24, 18)});
    require(Cpu(*live).u32(created + 36) == 18, "Read group before allocating the list");
    if (regular != expanded) {
        c.put8(nation + 0x120, 0xfb);
        auto small = suite.compare(*s, fn, {.reply = Register{}, .repeat_unobserved = true});
        Cpu reduced(*small);
        require(reduced.u32(count) == regular && reduced.u16(group + 8) == regular, "Lower divisions disabled");
        c.put8(nation + 0x120, 4);
    }
    if (entry == 0x10440d30 || entry == 0x10446ef0) {
        for (Word value : {0x3e006, 0x3e007, 0x3e008}) {
            c.put32(version, value);
            auto legacy = suite.compare(*s, fn, {.reply = Register{}, .repeat_unobserved = true});
            Cpu old(*legacy);
            if (entry == 0x10440d30) {
                require(old.u32(created + 6 * 32 + 20) == (value < 0x3e007 ? 0 : file), "Italian version gate");
            } else {
                const bool converting = value >= 0x3e007;
                require(old.u32(deleted) == (converting ? 4u : 0u), "Old Norwegian records");
                if (value == 0x3e007) {
                    interrupt(old.u32(calls));
                    for (unsigned omit = 1; omit <= old.u32(count); ++omit)
                        suite.compare(*s, fn, {.reply = Register{omit}});
                    c.set(4, 0);
                    suite.compare(*s, fn, {.reply = Register{}});
                    c.set(4, file);
                }
            }
        }
    }
    // A null table entry still occupies its saved register. In
    // particular, do not reload the TOC slot to resolve a null ID cell.
    std::set<Word> badCells;
    for (const auto& award : specs) {
        for (auto offset : {award.title, award.competition}) {
            if (!offset || !badCells.insert(toc + offset).second) continue;
            const auto cell = c.u32(toc + offset);
            c.put32(toc + offset, 0);
            suite.compare(*s, fn, {.reply = Register{}, .fault = true});
            c.put32(toc + offset, cell);
        }
    }
    c.set(2, missing);
    suite.compare(*s, fn, {.fault = true});
    c.set(2, toc);
    c.set(3, missing);
    suite.compare(*s, fn, {.reply = Register{}, .fault = true});
}

void registrationChecks() {
    registration(0x10435940, owner::registerArgentina, 2, 2, owner::argentinaAwards);
    registration(0x1043a0a0, owner::registerBelgium, 11, 11, owner::belgiumAwards);
    registration(0x1043a900, owner::registerBrazil, 58, 58, owner::brazilAwards);
    registration(0x1043ca40, owner::registerDenmark, 10, 10, owner::denmarkAwards);
    registration(0x1043d2c0, owner::registerEngland, 26, 32, owner::englandAwards);
    registration(0x1043e690, owner::registerFrance, 21, 21, owner::franceAwards);
    registration(0x1043f4b0, owner::registerGermany, 14, 14, owner::germanyAwards);
    registration(0x1043ff00, owner::registerHolland, 10, 10, owner::hollandAwards);
    registration(0x10440d30, owner::registerItaly, 25, 40, owner::italyAwards);
    registration(0x10442360, owner::registerJapan, 8, 8, owner::japanAwards);
    registration(0x10446ef0, owner::registerNorway, 11, 11, owner::norwayAwards);
    registration(0x10447bb0, owner::registerPortugal, 12, 12, owner::portugalAwards);
    registration(0x10448500, owner::registerScotland, 27, 27, owner::scotlandAwards);
    registration(0x104497d0, owner::registerSpain, 8, 8, owner::spainAwards);
    registration(0x10449ea0, owner::registerSweden, 10, 10, owner::swedenAwards);
    registration(0x1044c210, owner::registerUsa, 7, 7, owner::usaAwards);
    registration(0x106ae140, owner::registerAustralia, 9, 9, owner::australiaAwards);
    registration(0x106ae940, owner::registerCroatia, 9, 9, owner::croatiaAwards);
    registration(0x106af0c0, owner::registerFinland, 14, 14, owner::finlandAwards);
    registration(0x106afb30, owner::registerGreece, 10, 10, owner::greeceAwards);
    registration(0x106b0350, owner::registerIreland, 18, 18, owner::irelandAwards);
    registration(0x106b1090, owner::registerNorthernIreland, 13, 13, owner::northernIrelandAwards);
    registration(0x106b1b70, owner::registerOldFinland, 11, 11, owner::oldFinlandAwards);
    registration(0x106b23d0, owner::registerOldFrance, 14, 14, owner::oldFranceAwards);
    registration(0x106b3450, owner::registerOldIreland, 17, 17, owner::oldIrelandAwards);
    registration(0x106b4080, owner::registerPoland, 10, 10, owner::polandAwards);
    registration(0x106b48a0, owner::registerRussia, 7, 7, owner::russiaAwards);
    registration(0x106b4f70, owner::registerTurkey, 6, 6, owner::turkeyAwards);
    registration(0x106b5580, owner::registerWales, 6, 6, owner::walesAwards);
}

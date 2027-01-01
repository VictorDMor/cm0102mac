// Included in the startup checker's fixture namespace.
struct BuilderCase {
    int disk{}, memory{}, failService{}, failHeap{}, failStage{}, option{}, retry{};
    bool noMemoryCheck{}, noWorld{}, refuseWorld{}, removeMedia{}, noMediaName{}, noWrap{}, empty{};
    Word settings{}, background{};
    int fault{};
};

void createCases() {
    constexpr Word entry = 0x10343630, top = stack - 0xc90, today = fixture + 0x5200, cutoff = fixture + 0x5210;
    constexpr Word people = fixture + 0x6000, players = fixture + 0x7000, rows = fixture + 0x3000,
                   clubs = fixture + 0x4000, lists = fixture + 0x5000, nations = fixture + 0x8000;
    constexpr int slots[]{
        -0x62dc, -0x62d8, -0x7b50, -0x741c, -0x62d4, -0x7b9c, -0x7984, -0x765c, -0x7b98, -0x7be8, -0x7a10,
        -0x7be0, -0x7be4, -0x74b4, -0x74b8, -0x79e4, -0x7ab0, -0x6338, -0x6318, -0x7a6c, -0x7a54,
        -0x7b1c, -0x7bf0, -0x7b54, -0x7a48, -0x62e0, -0x7b48, -0x7b4c, -0x7afc, -0x7b3c, -0x7ad4, -0x7424,
        -0x7aa4, -0x7bb4, -0x7ba4, -0x7b24, -0x7484, -0x7440, -0x7ba0, -0x7a64, -0x7b20, -0x742c, -0x7a60,
        -0x7a98, -0x7b34, -0x7ab8, -0x7b7c, -0x7b40, -0x7b28, -0x79f0, -0x7b94, -0x7978, -0x7428, -0x7444,
        -0x7aac, -0x7a7c, -0x7570};
    std::mt19937 random(seed);
    const auto run = [&](BuilderCase test, unsigned stop = 0) {
        auto s = input(entry, random());
        Cpu c(*s);
        for (auto slot : slots) c.put32(toc + slot, cell(slot));
        DrawInput::reset(c, 23, 0, test.noWrap ? 64 : 0);
        // The separate coefficients must not overlap the count at TOC -0x62d8.
        constexpr Word factors = fixture + 0x2400;
        c.put32(toc - 0x4ee4, factors);
        c.put64(factors + 0x10, 0x4330000080000000ull);
        c.put_f64(factors + 0x20, 0.5);
        c.put_f64(factors + 0x28, 0.25);
        c.put32(toc - 0x4eec, options + 0x40);
        c.put32(toc - 0x4ef0, options + 0x60);
        storeText(c, options + 0x40, test.noMediaName ? "" : "\3abc");
        storeText(c, options + 0x60, "\3def");
        c.put32(toc - 0x7b80, today);
        c.put32(toc - 0x7a9c, cutoff);
        c.put8(cell(-0x741c), !test.noMemoryCheck);
        c.put8(cell(-0x7ab0), 0xfb);
        c.put32(cell(-0x7b98), test.noWorld ? 0 : nations);
        c.put32(cell(-0x7a10), 2);
        c.put32(cell(-0x7b50), test.empty ? 0 : 2);
        c.put32(cell(-0x7be8), clubs);
        c.put32(cell(-0x7be4), test.empty ? 0 : 10);
        c.put32(cell(-0x7be0), people);
        c.put8(cell(-0x6338), test.background == 1);
        c.put8(cell(-0x6318), test.background == 2);
        c.put32(preferences + 4, test.settings | 7);
        c.put32(clubs + 0x98, people);
        c.put32(clubs + 0x98 + 4, people + 8 * 0x70);
        c.put32(clubs + 0x248 + 0x98 + 49 * 4, people + 8 * 0x70);
        for (Word i = 0; i < 10; ++i) {
            const auto person = people + i * 0x70;
            c.put32(person + 0x14, i == 7 ? 0 : players + i * 16);
            c.put32(person + 0x24, i == 8 ? 0 : clubs);
            c.put32(person + 12, i == 0 ? 0 : nations);
            c.put16(players + i * 16 + 4, i == 1 ? 5 : 192);
            c.put8(person + 0x61, i == 2 || i == 4 ? 0 : i == 5 || i == 6 ? 0xf8 : 10);
            for (auto field : {person + 0x4c, person + 0x3c}) {
                c.put16(field, i == 0 ? 180 : i == 1 ? 181 : 179);
                c.put16(field + 2, i == 2 ? 2000 : i == 3 ? 2002 : 2001);
                c.put8(field + 4, 3);
            }
        }
        for (Word i = 0; i < 1000; ++i) c.put8(rows + i, random());
        if (test.fault) c.put32(toc + test.fault, 0x26660000);
        const int capacity = test.settings & 0x400 ? 5000 : test.settings & 0x800 ? 20000 : 10000;
        struct Trace {
            int probes{}, step{}, heap{}, staff{}, calls{}, options{}, exits{}, dialogs{}, knowledge{}, wraps{};
            int attempts{}, ready{}, background{};
            unsigned last{};
        } trace;
        const auto reply = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            if (n == 1) trace = {};
            trace.last = n;
            require(cpu.sp() == top, "Builder frame");
            switch (target) {
            case 0x1073afc0:
                ++trace.probes;
                return (trace.probes == 11 ? capacity * 3580 / 1048576 : 25) - (trace.probes == test.disk);
            case 0x1073b0b0:
                require(!test.noMemoryCheck, "Disabled builder memory check");
                return (trace.probes == 1 ? 4 : 2) - (trace.probes == test.memory);
            case 0x1077fee0:
                require(cpu.r(5) == top + 0x7c8 && cpu.r(6) == top + 0x780, "Builder media buffers");
                if (!test.noMediaName) require(readText(cpu, cpu.r(5) + 1) == "adbecf", "Builder name");
                cpu.put32(top + 0x14, toc);
                return ++trace.attempts <= test.retry ? 0xfffffffe : 0x10000;
            case 0x1009ef90:
                if (!test.refuseWorld) cpu.put32(cell(-0x7b98), nations);
                return test.refuseWorld ? 0xff00 : 0xff01;
            case 0x1077dda0: return test.option & (1 << trace.options++);
            case 0x10775130:
                if (++trace.heap == test.failHeap) return 0;
                return trace.heap == 1 ? lists : trace.heap == 2 ? rows : lists + 128;
            case 0x10717cb0:
                require(cpu.r(3) == top + 0x4c && cpu.r(4) == cutoff && cpu.r(5) == 4, "Preseason cutoff");
                cpu.put16(cpu.r(3), 180);
                cpu.put16(cpu.r(3) + 2, 2001);
                cpu.put8(cpu.r(3) + 4, 1);
                break;
            case 0x10718130: {
                constexpr Word days[]{214, 215, 274, 275, 214, 215, 214, 20, 20, 315};
                return days[trace.staff++];
            }
            case 0x1077b770: return 0xcafe1245 + ++trace.wraps;
            case 0x100cab10: return ++trace.calls % 2 ? 1 : 0x100;
            case 0x100b2b50: ++trace.background; break;
            case 0x10743120:
                ++trace.step;
                require(cpu.r(3) == manager && cpu.r(4) == top + 0xb58 && cpu.r(5) ==
                            Word(trace.step - (trace.step >= 28) - (trace.step == 46)) &&
                            cpu.r(6) == 44 && cpu.r(7) == Word(-1), "New game progress");
                break;
            case 0x10773520: return trace.step == test.failService ? 0 : fixture + 0x8000 + trace.step * 4;
            case 0x10191c40: case 0x10191cd0: case 0x10354cb0:
                return trace.step == test.failStage ? 0x100 : 0x180;
            case 0x1029e610: require(cpu.r(5) == Word(capacity), "Match statistics size"); break;
            case 0x106fd120:
                ++trace.knowledge;
                if (test.removeMedia) cpu.put32(cell(-0x7b94), 0);
                break;
            case 0x1076f7d0: ++trace.exits; break;
            case 0x10769b60: ++trace.dialogs; break;
            case 0x10119070: ++trace.ready; break;
            }
            return 0xa5000000 + n;
        };
        check_return(suite, *s, setup_start::createWorld, reply, stop, test.fault != 0);
        return trace;
    };
    const auto full = run({});
    require(full.ready == 1 && full.staff == 10 && full.wraps && full.step == 46 && full.probes == 46, "New world");
    require(run({.option = 15, .retry = 2, .noWorld = true, .noWrap = true, .background = 1}).attempts == 3,
            "Retry world media");
    require(run({.noMemoryCheck = true, .noMediaName = true, .empty = true, .background = 2}).background == 0,
            "Empty database without optional processing");
    require(!run({.noWorld = true, .refuseWorld = true}).step, "No database");
    require(!run({.noWrap = true}).wraps, "Pooled draws without refill");
    for (Word flags : {0u, 0x400u, 0x800u, 0xc00u}) {
        require(run({.settings = flags}).ready == 1, "Match history capacity");
        require(run({.disk = 11, .settings = flags}).step == 10, "Match history disk limit");
    }
    for (int i = 1; i <= 3; ++i)
        require(run({.failHeap = i, .empty = true}).exits == 1, "Array allocation exit");
    for (int stage : {2, 28, 29}) {
        const auto result = run({.failStage = stage});
        require(result.step == stage && result.dialogs == 1 && !result.ready, "Rejected service stage");
    }
    for (int step = 1; step <= 46; ++step) {
        for (const auto& failure : {BuilderCase{.disk = step}, BuilderCase{.memory = step}}) {
            const auto t = run(failure);
            require(t.probes == step && t.step == step - 1 && !t.ready, "Creation space guard");
        }
        if (step < 3 || step == 28 || step == 29 || step == 31 || step == 34 || step == 36 || step == 42) continue;
        const auto t = run({.failService = step});
        require(t.step == (step == 40 ? 46 : step) && t.dialogs == (step != 40) && t.ready == (step == 40),
                "Creation service allocation");
    }
    require(run({.removeMedia = true}).step == 40, "Knowledge creation retests media");
    for (int fault : {-0x4eec, -0x7b98, -0x7be0, -0x4ee4, -0x7be8, -0x7b94, -0x79e4}) run({.fault = fault});
    for (unsigned i = 1; i <= full.last; ++i) run({}, i);
}

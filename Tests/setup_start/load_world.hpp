// Included in the startup checker's fixture namespace.
struct LoaderCase {
    int disk{}, memory{}, failService{}, failHeap{}, failStage{};
    int bytes = 0x2643210;
    unsigned shortRead{}, changeCount{}, retry{}, overrideAt{};
    Word version = 0xfffc1fba, overrideValue{}, rows = 18, clubs = 3, primary = 2;
    bool noMemoryCheck{}, noWorld{}, nullPath{}, removeMedia{}, skipFlags{}, noManagers{}, noMediaName{};
    Word year = 2001, day = 250, rule = 0, years = 5;
    int fault{};
};

void loadCases() {
    constexpr Word entry = 0x10346bc0, top = stack - 0x2070, today = fixture + 0x5200, cutoff = fixture + 0x5210;
    constexpr Word people = fixture + 0x6000, names = fixture + 0x7000, cache = fixture + 0x3000,
                   scratch = fixture + 0x4000, lists = fixture + 0x5000, handle = 0x15661122;
    constexpr int slots[]{
        -0x7b74, -0x79e0, -0x79dc, -0x62dc, -0x62d8, -0x7b50, -0x741c, -0x7450, -0x62d4, -0x7a9c, -0x79ec,
        -0x7434, -0x7438, -0x62b8, -0x62b4, -0x64c4, -0x7b9c, -0x7984, -0x765c, -0x7414, -0x6434, -0x7b98,
        -0x7be0, -0x7be4, -0x74b4, -0x74b8, -0x7430, -0x79e4, -0x7a68, -0x7990, -0x7ab0, -0x7a6c, -0x7a54,
        -0x7b1c, -0x7bf0, -0x7b54, -0x7a48, -0x62e0, -0x7b48, -0x7b4c, -0x7afc, -0x7b3c, -0x7ad4, -0x7424,
        -0x7aa4, -0x7bb4, -0x7ba4, -0x7b24, -0x7484, -0x7440, -0x7ba0, -0x7a64, -0x7b20, -0x742c, -0x7a60,
        -0x7a98, -0x7b34, -0x7ab8, -0x7b7c, -0x7b40, -0x7b28, -0x79f0, -0x7b94, -0x7978, -0x7428, -0x7444,
        -0x7aac, -0x7a7c, -0x7570, -0x63c8};
    std::mt19937 random(seed);
    const auto run = [&](LoaderCase test, unsigned stop = 0) {
        auto s = input(entry, random());
        s->memory.map(stack - 0x4000, 0x2000);
        Cpu c(*s);
        c.set(3, test.nullPath ? 0 : path);
        for (auto slot : slots) c.put32(toc + slot, cell(slot));
        c.put32(toc - 0x4ef4, options);
        c.put32(toc - 0x4ef8, options + 0x20);
        storeText(c, options, test.noMediaName ? "" : "\3abc");
        storeText(c, options + 0x20, "\3def");
        c.put32(toc - 0x7b80, today);
        c.put32(toc - 0x79e8, cutoff);
        c.put16(cutoff, 250);
        c.put16(cutoff + 2, 2001);
        c.put8(cell(-0x7430), !test.skipFlags);
        c.put8(cell(-0x7a68), test.rule);
        c.put8(cell(-0x7990), test.years);
        c.put8(cell(-0x741c), !test.noMemoryCheck);
        c.put8(cell(-0x7ab0), 0xfb);
        c.put32(cell(-0x7b98), test.noWorld ? 0 : fixture + 0x8000);
        c.put32(cell(-0x7b50), test.clubs);
        c.put32(cell(-0x7be4), 18);
        c.put32(cell(-0x7be0), people);
        for (Word i = 0; i < 18; ++i) {
            const auto person = people + i * 0x70;
            c.put8(person + 0x6b, !test.noManagers && (i == 1 || i == 2 || i == 17) ? 5 : 4);
            for (Word n = 0; n < 3; ++n) {
                c.put32(person + 0x28 + 4 * n, names + i * 12 + n * 4);
                c.put8(names + i * 12 + n * 4, 0x30 + n);
            }
        }
        for (Word i = 0; i < 1800; ++i) c.put8(cache + i, random());
        if (test.fault) c.put32(toc + test.fault, 0x26660000);
        struct Trace {
            int probes{}, step{}, heap{}, managers{}, releases{}, exits{}, dialogs{}, knowledge{}, flags{};
            unsigned last{}, reads{}, attempts{}, closes{}, restored{}, changes{};
        } trace;
        const auto reply = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            if (n == 1) trace = {};
            trace.last = n;
            require(cpu.sp() == top, "Loader frame");
            const auto back = cpu.lr();
            switch (target) {
            case 0x1073afc0: {
                ++trace.probes;
                const int size = test.bytes / (1 << 20);
                const int threshold = trace.probes == 2 && size ? size : 25;
                return Word(threshold - (trace.probes == test.disk));
            }
            case 0x1073b0b0:
                require(!test.noMemoryCheck, "Disabled load memory check");
                return (trace.probes == 1 ? 4 : 2) - (trace.probes == test.memory);
            case 0x1077fee0:
                require(cpu.r(5) == top + 0xc54 && cpu.r(6) == top + 0xc0c, "Media buffers");
                if (!test.noMediaName) require(readText(cpu, cpu.r(5) + 1) == "adbecf", "Media interleaving");
                cpu.put32(top + 0x14, toc);
                return ++trace.attempts <= test.retry ? 0xfffffffe : 0x10000;
            case 0x100a4e50: ++trace.releases; break;
            case 0x1009ef30: return 0;
            case 0x10743120:
                ++trace.step;
                require(cpu.r(3) == manager && cpu.r(4) == top + 0xfe4 && cpu.r(5) == Word(std::min(trace.step, 45)) &&
                            cpu.r(6) == 45 && cpu.r(7) == Word(-1), "Load progress sequence");
                break;
            case 0x10748810: return Word(test.bytes);
            case 0x10748460: return test.failStage == 2 ? 0x100 : 0x180;
            case 0x107475b0: return test.failStage == 3 ? 0 : handle;
            case 0x10747a80: {
                require(cpu.r(6) == handle, "Load file handle");
                const auto field = ++trace.reads;
                const auto dest = cpu.r(3);
                const auto count = cpu.r(5);
                if (field == test.shortRead) return count - 1;
                if (field == test.changeCount) {
                    const auto slot = dest == lists ? -0x62dc : dest == lists + 0x80 ? -0x7b50 : -0x62d8;
                    cpu.put32(cell(slot), count + 1);
                }
                if (dest == top + 0x38) cpu.put32(dest, test.version);
                else if (dest == top + 0x3c) cpu.put32(dest, test.primary);
                else if (dest == cell(-0x62d8)) cpu.put32(dest, test.rows);
                else if (dest == top + 0x2a0) {
                    cpu.put16(dest, test.day);
                    cpu.put16(dest + 2, test.year);
                    cpu.put8(dest + 4, 0x10);
                } else if (dest == top + 0x10ac) cpu.put32(top + 0x2018, 0xbabababa);
                else if (dest == scratch || dest == cache) {
                    for (Word i = 0; i < cpu.r(4) * count; ++i) cpu.put8(dest + i, 0x7d + 37 * i);
                }
                return count;
            }
            case 0x10747900: ++trace.closes; break;
            case 0x10775550:
                if (back == test.overrideAt) return test.overrideValue;
                return std::int32_t(cpu.r(3)) < 0 ? -cpu.r(3) : cpu.r(3);
            case 0x10775130:
                if (++trace.heap == test.failHeap) return 0;
                if (back == 0x10347a64) return cache;
                if (back == 0x10348900) return lists;
                if (back == 0x10348a00 || back == 0x10348b4c) return lists + 0x80;
                return scratch;
            case 0x10773520: return test.failService == trace.step ? 0 : 0x51000000 + trace.step * 256;
            case 0x10190180:
            case 0x10191c40:
            case 0x10191cd0:
            case 0x10354cb0: return test.failStage == trace.step ? 0x100 : 0x180;
            case 0x1073f900: ++trace.managers; break;
            case 0x100c2800: ++trace.restored; break;
            case 0x106fd120:
                ++trace.knowledge;
                if (test.removeMedia) cpu.put32(cell(-0x7b94), 0);
                break;
            case 0x10355f70: ++trace.flags; break;
            case 0x100edaf0: ++trace.changes; break;
            case 0x1076f7d0: ++trace.exits; break;
            case 0x10769b60: ++trace.dialogs; break;
            }
            return 0xa5000000 + n;
        };
        check_return(suite, *s, setup_start::loadWorld, reply, stop, test.fault != 0);
        return trace;
    };
    const auto full = run({});
    require(full.reads == 16 && full.step == 46 && full.probes == 46 && full.flags == 1 && full.closes == 1 &&
                full.managers == 2 && full.knowledge == 1 && full.releases == 1 && !full.dialogs && !full.changes,
            "Complete load");
    for (Word v : {0x3e017, 0x3e018, 0x3e021, 0x3e022, 0x3e023, 0x3e026, 0x3e027, 0x3e031, 0x3e032,
                   0x3e038, 0x3e039, 0x3e041, 0x3e042, 0x3e044, 0x3e045, 0x3e046}) {
        const auto t = run({.version = v});
        require(t.step == 46 && t.closes == 1 && t.restored == (v < 0x3e032 ? 18u : 0u) &&
                    t.flags == (v >= 0x3e039) && t.reads == 13u + (v >= 0x3e023) + 2 * (v >= 0x3e022),
                "Version boundaries");
    }
    // Only a changed version result can enter the two 16-byte branches.
    for (unsigned call : {0x10347e50, 0x103481a0}) {
        run({.overrideAt = call, .overrideValue = 0x3e000});
        run({.overrideAt = call, .overrideValue = 0x3e000, .rows = 0});
    }
    require(run({.retry = 2, .noWorld = true}).dialogs == 2, "Media selection retry");
    run({.noMemoryCheck = true, .noWorld = true, .skipFlags = true, .noManagers = true, .noMediaName = true});
    run({.nullPath = true});
    run({.rows = 0, .clubs = 0, .primary = Word(-1)});
    run({.version = 0x3e017, .rows = 0, .clubs = 0});
    run({.version = 0x3e044, .rows = 0});
    for (int bytes : {0, 1, -1, 1048575, 1048576, -1048576, -1048577, 0x7fffffff, std::numeric_limits<int>::min()}) {
        run({.bytes = bytes});
        run({.disk = 2, .bytes = bytes});
    }
    require(!run({.year = 2000}).changes && !run({.day = 249}).changes && run({.year = 2002}).changes == 1 &&
                run({.day = 251}).changes == 1 && !run({.day = 251, .rule = 1}).changes &&
                run({.day = 251, .rule = 1, .years = 4}).changes == 1, "Post-load date and rules");
    for (int stage : {2, 3, 5, 6, 31, 32}) {
        const auto result = run({.failStage = stage});
        require(result.step == stage && result.dialogs == 1, "Failed loader stage");
    }
    for (int i = 1; i <= 46; ++i) {
        for (const auto& failure : {LoaderCase{.disk = i}, LoaderCase{.memory = i}}) {
            const auto trace = run(failure);
            require(trace.probes == i && trace.step == i - 1 && !trace.flags, "Load space failure");
        }
        if (i < 7 || i == 31 || i == 32) continue;
        const auto result = run({.failService = i});
        require(result.step == (i == 41 ? 46 : i) && result.dialogs == (i != 41) && result.flags == (i == 41),
                "World service allocation");
    }
    require(run({.removeMedia = true}).step == 41, "Knowledge checks media after construction");
    for (unsigned i = 1; i <= 16; ++i) {
        const auto result = run({.shortRead = i});
        require(result.reads == i && result.closes == 1 && result.dialogs == 1 && result.step == 3, "Short read");
        if (i >= 14) require(run({.changeCount = i}).dialogs == 1, "Read count rechecked");
    }
    run({.shortRead = 2, .version = 0x3e023});
    for (Word version : {0x3e017, 0x3e044}) {
        run({.failHeap = 2, .shortRead = version == 0x3e017 ? 13u : 14u, .version = version});
        run({.failHeap = 4, .version = version});
    }
    for (unsigned call : {0x10347e50, 0x103481a0})
        run({.failHeap = 2, .shortRead = 14, .overrideAt = call, .overrideValue = 0x3e000});
    for (int i = 1; i <= 3; ++i)
        require(run({.failHeap = i}).exits == 1, "Array allocation exit");
    for (int fault : {-0x4ef4, -0x7b98, -0x7b9c, -0x7be0, -0x7b94, -0x63c8}) run({.fault = fault});
    for (unsigned i = 1; i <= full.last; ++i) run({}, i);
}

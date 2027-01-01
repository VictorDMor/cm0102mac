// Included in the startup checker's fixture namespace.
struct SaveCase {
    Word options = 0x60000000, kind = 22;
    int disk = -1, memory = -1;
    unsigned shortWrite{}, changeCount{}, failRemove{};
    bool nullPath{}, missing{}, noMemoryCheck{}, exists{}, failOpen{}, failKey{}, failBundle{}, failRename{};
    bool noMedia{}, noKnowledge{}, removeMedia{}, changeOptions{}, empty{};
    int fault{};
};

void saveCases() {
    constexpr int services[]{
        -0x7a54, -0x7b1c, -0x7bf0, -0x7b54, -0x7a48, -0x62e0, -0x7b48, -0x7b4c, -0x7b3c, -0x7ad4, -0x7afc,
        -0x7a6c, -0x7424, -0x7aa4, -0x7bb4, -0x7ba4, -0x7b24, -0x7484, -0x7440, -0x7ba0, -0x7a64, -0x742c,
        -0x7a60, -0x7b7c, -0x7ab8, -0x7b40, -0x7b28, -0x7b94, -0x7978, -0x79f0, -0x7428, -0x7444, -0x7a7c, -0x7a98};
    constexpr Word entry = 0x1034ba30, top = stack - 0x1790, output = top + 0x4f8, date = fixture + 0x5200;
    std::mt19937 random(seed);
    const auto run = [&](SaveCase test, unsigned stop = 0) {
        auto s = input(entry, random());
        Cpu c(*s);
        c.set({{3, test.nullPath ? 0 : path}, {4, test.kind}});
        for (auto slot : {-0x7b74, -0x79e0, -0x79dc, -0x62dc, -0x62d8, -0x7b50, -0x741c, -0x7450, -0x62d4,
                          -0x7a9c, -0x79ec, -0x7434, -0x7438, -0x62b8, -0x62b4, -0x64c4, -0x7b9c, -0x7984, -0x765c,
                          -0x7414, -0x6434})
            c.put32(toc + slot, cell(slot));
        for (auto slot : services) {
            c.put32(toc + slot, cell(slot));
            c.put32(cell(slot), test.missing ? 0 : cell(slot) + 0x3000);
        }
        if (!test.missing) {
            const auto object = c.u32(cell(-0x7b54));
            c.put32(object, fixture + 0x6100);
            c.put32(fixture + 0x6124, 0x12345678);
            c.put32(cell(-0x64c4), fixture + 0x6400);
            c.put32(fixture + 0x6468, 0x1234);
        }
        if (test.noMedia) c.put32(cell(-0x7b94), 0);
        if (test.noKnowledge) c.put32(cell(-0x7978), 0);
        c.put32(toc - 0x7b80, date);
        c.put32(toc - 0x63c8, date + 16);
        c.put16(date, random());
        c.put16(date + 2, 2004);
        c.put8(date + 4, 1);
        c.put8(cell(-0x6434), 1);
        c.put8(cell(-0x63c0), 0);
        c.put32(preferences + 4, test.options);
        c.put8(cell(-0x741c), test.noMemoryCheck ? 0 : 0x80);
        for (auto slot : {-0x7b9c, -0x7984, -0x765c, -0x7414}) c.put32(cell(slot), cell(slot) + 0x7000);
        for (auto slot : {-0x62d8, -0x62dc, -0x7b50}) c.put32(cell(slot), test.empty ? 0 : random() % 50 + 2);
        if (test.fault) c.put32(cell(test.fault), 0x26660000);
        struct Trace {
            int probes{}, step{};
            unsigned writes{}, removes{}, closes{}, dialogs{}, renames{}, knowledge{}, last{};
        } trace;
        const auto reply = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            if (n == 1) trace = {};
            trace.last = n;
            require(cpu.sp() == top && cpu.u32(cell(-0x7b74)) == 0xfffc1fba, "Writer frame and version");
            switch (target) {
            case 0x10715880:
                require(cpu.r(3) == top + 0x1724, "Writer date location");
                break;
            case 0x1073afc0:
                require(!cpu.r(3), "Save disk query");
                return ++trace.probes == test.disk ? 24 : 25;
            case 0x1073b0b0:
                require(!test.noMemoryCheck, "Disabled save memory check");
                return (trace.step == 16 ? 2 : 1) - (trace.probes == test.memory);
            case 0x10776690:
                require(cpu.r(3) == path || cpu.r(3) == output, "Save cleanup path");
                return ++trace.removes == test.failRemove ? Word(-1) : 0;
            case 0x10746280: return options;
            case 0x10739d60: return test.exists ? 0x180 : 0x100;
            case 0x1009ef60:
                require(cpu.r(3) == output && cpu.r(4) == test.kind &&
                            cpu.r(5) == (test.options & 0x8000 ? 3u : 4u), "Writer database mode");
                if (test.changeOptions) cpu.put32(preferences + 4, test.options ^ 0x20008000);
                break;
            case 0x10743120:
                ++trace.step;
                require(cpu.r(3) == manager && cpu.r(4) == top + 0x6f8 && cpu.r(5) == Word(trace.step) &&
                            cpu.r(6) == 37 && cpu.r(7) == Word(-1), "Archive progress sequence");
                break;
            case 0x107475b0: return test.failOpen ? 0 : 0x56780000;
            case 0x10747cc0: {
                require(cpu.r(6) == 0x56780000, "Save handle");
                const auto field = ++trace.writes;
                if (field == 12)
                    require(cpu.u32(cpu.r(3)) == (test.missing ? Word(-1) : 0x1234), "Primary nation on disk");
                if (field == test.changeCount) {
                    constexpr int counts[]{-0x62d8, -0x62dc, -0x7b50};
                    cpu.put32(cell(counts[field - 14]), cpu.r(5) + 1);
                }
                return cpu.r(5) - (field == test.shortWrite);
            }
            case 0x10747900: ++trace.closes; break;
            case 0x10769b60: ++trace.dialogs; break;
            case 0x10781320:
                require(cpu.r(12) == 0x12345678 && cpu.r(4) == 1, "Database callback");
                cpu.put32(top + 0x14, toc);
                break;
            case 0x10191ee0: return test.failKey ? 0x100 : 0x180;
            case 0x10647420:
                if (test.removeMedia) cpu.put32(cell(-0x7b94), 0);
                break;
            case 0x106fd6d0:
                ++trace.knowledge;
                require(bool(cpu.r(3)) == !test.noKnowledge, "Knowledge argument");
                break;
            case 0x107485f0: return test.failBundle ? 0x100 : 0x180;
            case 0x107766c0:
                require(cpu.r(3) == output && cpu.r(4) == path, "Publish destination");
                ++trace.renames;
                return test.failRename ? Word(-1) : 0;
            }
            return 0xa5000000 + n;
        };
        check_return(suite, *s, setup_start::saveWorld, reply, stop, test.fault != 0);
        return trace;
    };
    const auto full = run({});
    require(full.step == 37 && full.probes == 39 && full.writes == 16 && full.closes == 1 && full.knowledge == 1 &&
                full.renames == 1 && !full.dialogs, "Complete save");
    run({.options = 0, .kind = 23, .missing = true, .noMemoryCheck = true, .empty = true});
    run({.options = 0x8000, .exists = true});
    run({.options = 0x20008000, .exists = true});
    run({.options = 0x40000000, .noMemoryCheck = true});
    run({.options = 0x60000000, .noMemoryCheck = true});
    run({.options = 0x20000000, .changeOptions = true});
    run({.options = 0, .changeOptions = true});
    run({.nullPath = true});
    run({.disk = 1, .nullPath = true});
    run({.memory = 1, .nullPath = true});
    run({.failRemove = 1, .exists = true});
    require(run({.failRemove = 2, .exists = true}).renames == 1, "Rename after remove alert");
    require(run({.exists = true, .failRename = true}).dialogs == 0, "Original ignores rename failure");
    run({.failOpen = true});
    run({.failKey = true});
    run({.failBundle = true});
    run({.options = 0x8000, .failBundle = true});
    require(!run({.noMedia = true}).knowledge && run({.noKnowledge = true}).knowledge == 1 &&
                !run({.removeMedia = true}).knowledge, "Knowledge uses the current media gate");
    for (int i = 1; i <= 39; ++i) {
        for (const auto failure : {SaveCase{.disk = i}, SaveCase{.memory = i}}) {
            const auto trace = run(failure);
            require(trace.probes == i && trace.step == std::max(0, i - 3) && trace.removes == unsigned(i != 19) &&
                        !trace.renames, "Save space failure cleanup");
        }
    }
    for (unsigned i = 1; i <= 16; ++i) {
        const auto trace = run({.shortWrite = i});
        require(trace.writes == i && trace.closes == 1 && trace.dialogs == 1 && trace.step == 1, "Short header write");
        if (i >= 14) require(run({.changeCount = i}).dialogs == 1, "Array length recheck");
    }
    for (auto slot : {-0x7ac8, -0x64c4, -0x7b54}) run({.fault = slot});
    for (unsigned i = 1; i <= full.last; ++i) run({}, i);
}

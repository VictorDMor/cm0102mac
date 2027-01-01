// Included in the startup checker's fixture namespace.
void archiveFilters() {
    std::mt19937 random(seed);
    for (bool saved : {false, true}) {
        const auto filter = saved ? setup_start::savedGameFilter : setup_start::quickStartFilter;
        const auto test = [&](bool present, Word kind, unsigned stop = 0) {
            auto s = input(saved ? 0x10355820 : 0x103558e0, random());
            Cpu(*s).set(3, present ? path : 0);
            unsigned lookups = 0, alerts = 0;
            check_return(suite, *s, filter, [&](State& state, Word target, unsigned) -> Word {
                Cpu c(state);
                if (target == 0x107481d0) {
                    require(present && c.r(3) == path, "Filter path");
                    ++lookups;
                    return kind;
                }
                require(!present, "Unexpected archive filter alert");
                if (target == 0x1077b720) {
                    require(c.r(8) == (saved ? 0x34dd : 0x34f8), "Archive filter source");
                    ++alerts;
                }
                return 1;
            }, stop);
            if (!stop) require(lookups == 2 * present && alerts == 2 * !present, "Archive filter services");
        };
        test(false, 0);
        test(false, 0, 4);
        for (Word kind : {0u, 21u, 22u, 23u, 24u, 0x116u, 0xff17u, Word(-1)}) test(true, kind);
    }
}

void archiveTransfers() {
    std::mt19937 random(seed);
    constexpr Word enabled = cell(-0x7a68), years = cell(-0x7990), other = fixture + 0xb0;
    constexpr Word handle = fixture + 0x3000;
    enum class Failure { none, path, open, first, second };
    for (bool writing : {false, true}) {
        const auto operation = writing ? setup_start::writeSetupFlags : setup_start::readSetupFlags;
        const auto test = [&](Word flag, Word duration, Failure failure, Word count = 0, unsigned stop = 0) {
            auto s = input(writing ? 0x10355d60 : 0x10355f70, random());
            Cpu c(*s);
            c.set(3, failure == Failure::path ? 0 : path);
            c.put32(toc - 0x7a68, enabled);
            c.put32(toc - 0x7990, years);
            c.put8(enabled, writing ? flag : 0xcc);
            c.put8(years, writing ? duration : 0xdd);
            c.put8(other, duration);
            unsigned closed = 0, alerts = 0;
            check_return(suite, *s, operation, [&](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                const auto slot = cpu.sp() + 0x38;
                if (target == 0x107475b0) {
                    require(cpu.r(3) == path && cpu.r(4) == pool + 0x267d && cpu.r(5) == writing &&
                            cpu.r(6) == 22 && cpu.r(7) == 4, "Settings member request");
                    return failure == Failure::open ? 0 : handle;
                }
                if (target == (writing ? 0x10747cc0 : 0x10747a80)) {
                    const bool first = n == 2;
                    require((first || n == 3) && cpu.r(3) == (first ? enabled : writing ? other : years) &&
                            cpu.r(4) == 1 && cpu.r(5) == 1 && cpu.r(6) == handle + !first &&
                            cpu.r(6) == cpu.u32(slot), "Settings transfer");
                    const auto value = first ? flag : duration;
                    if (writing) require(cpu.u8(cpu.r(3)) == value, "Settings value");
                    if (failure == (first ? Failure::first : Failure::second)) return count;
                    if (!writing) cpu.put8(cpu.r(3), value);
                    if (first) {
                        // The second write reloads the pointer. The reader
                        // retains the address it saw before opening the file.
                        cpu.put32(toc - 0x7990, other);
                        cpu.put32(slot, handle + 1);
                    }
                    return 1;
                }
                if (target == 0x10747900) {
                    ++closed;
                    require(cpu.r(3) == slot && cpu.u32(slot) == handle + (failure != Failure::first) &&
                            cpu.u8(cell(-0x7bac)) == (failure == Failure::none), "Settings close");
                    if (!writing) {
                        require(cpu.u8(enabled) == (failure == Failure::first ? 0xcc : flag) &&
                                cpu.u8(years) == (failure != Failure::none ? 0xdd : flag == 1 ? 5 : duration),
                                "Contract limit after read");
                    }
                    return 0x12345678;
                }
                require(failure != Failure::none, "Unexpected settings alert");
                if (target == 0x1077b720) {
                    constexpr Word offsets[] = {0, 0, 8, 14, 20};
                    require(cpu.r(8) == (writing ? 0x35a7 : 0x35d2) + offsets[unsigned(failure)], "Settings alert site");
                    ++alerts;
                }
                return 0x5678;
            }, stop);
            if (!stop)
                require(closed == 2 * (failure != Failure::path && failure != Failure::open) &&
                        alerts == 2 * (failure != Failure::none), "Settings close and alert counts");
        };
        for (Word flag : {0u, 1u, 2u, 0xffu}) {
            test(flag, 9, Failure::none);
            test(flag, 0xff, Failure::none);
        }
        test(1, 3, Failure::path);
        test(1, 3, Failure::open);
        for (auto error : {Failure::first, Failure::second})
            for (Word count : {0u, 2u, Word(-1)}) test(1, 3, error, count);
        test(1, 3, Failure::none, 0, 3);
        test(1, 3, Failure::second, 0, 7);
    }
}

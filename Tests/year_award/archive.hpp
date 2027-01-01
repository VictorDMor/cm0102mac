constexpr Word config = fixture + 0x2000, list = fixture + 0x2100, manager = fixture + 0x2200;

auto create(Word setup, Word file) {
    auto s = input(0x1044cad0);
    Cpu c(*s);
    c.set(10, 0x1ef);
    c.put32(stack + 0x38, setup);
    c.put32(stack + 0x3c, 0x123456ab);
    c.put32(stack + 0x40, file);
    c.put32(stack + 0x44, 0x3456);
    return s;
}

void lifetime() {
    for (Word setup : {0u, config}) for (Word file : {0u, stream}) for (Word receiver : {award, second})
        for (Word read : {0u, 1u, 0x100u, 255u}) for (Word allocation : {0u, list}) {
            auto s = create(setup, file);
            const bool loaded = file && (read & 255);
            const Reply service = [=](State& state, Word target, unsigned n) -> Word {
                Cpu c(state);
                if (n == 1) {
                    require(target == 0x10435ba0 && c.r(3) == award && c.r(10) == file &&
                                c.u32(c.sp() + 0x38) == 0x56, "Base award construction");
                    c.put32(stack + 0x18, receiver);
                } else if (target == 0x1044cc60) {
                    require(n == 2 && file && c.r(3) == receiver && c.r(4) == setup && c.r(5) == file &&
                                c.u32(receiver + 0x28) == Word(-1) && c.u32(receiver + 0x2c) == Word(-1),
                            "Restore history before allocating a new shortlist");
                    c.put32(receiver + 0x28, 72);
                    return read;
                } else if (target == 0x10773520) {
                    require(!loaded && setup && c.r(3) == 72, "Shortlist size");
                    return allocation;
                } else require(target == 0x10437cc0 && allocation && c.r(3) == allocation && c.r(4) == config &&
                                   !c.r(5), "Fresh shortlist after failed restore");
                return 0;
            };
            auto after = suite.compare(*s, owner::construct, {.reply = service, .repeat_unobserved = true});
            Cpu c(*after);
            require(c.r(3) == receiver && c.u32(receiver) == vtable && c.u8(receiver + 4) == 1 &&
                        c.u8(receiver + 0x20) == 0xef && c.u8(receiver + 0x21) == 0xab &&
                        c.u32(receiver + 0x24) == (setup && !loaded ? allocation : 0) &&
                        c.u32(receiver + 0x28) == (file ? 72 : Word(-1)) && c.u32(receiver + 0x2c) == Word(-1),
                    "Annual award state");
            if (setup && file && receiver == second && read == 0 && allocation)
                for (unsigned i = 1; i <= 4; ++i) suite.compare(*s, owner::construct, {.reply = service, .stop_at = i});
        }
    for (Word address : {0u, award}) for (Word sub : {0u, list}) for (Word deletion : {0u, 1u, 0xffffu, 0x10001u}) {
        auto s = input(0x1044cbe0);
        Cpu c(*s);
        c.set({{3, address}, {4, deletion}});
        c.put32(award + 0x24, sub);
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu a(state);
            require(address && a.u32(award) == vtable, "Restore annual vtable");
            if (n == 1 && sub) require(target == 0x10437e40 && a.r(3) == sub && a.r(4) == 1, "Release list");
            else if (n == 1 + unsigned(sub != 0))
                require(target == 0x10435c00 && a.r(3) == award && !a.r(4), "Release base award");
            else require(target == 0x107735a0 && a.r(3) == award && std::int16_t(deletion) > 0, "Delete object");
            return 0;
        };
        auto after = suite.compare(*s, owner::destroy, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == address, "Destruction result");
        if (sub && address && deletion == 1)
            for (unsigned i = 1; i <= 3; ++i) suite.compare(*s, owner::destroy, {.reply = service, .stop_at = i});
    }
    for (Word value : {0u, 1u, 0xffffu, Word(-1)}) {
        auto s = input(0x1044d210);
        Cpu c(*s);
        c.put32(toc - 0x7bb4, manager);
        c.put32(manager, second);
        c.put32(award + 0x28, value);
        const Reply service = [=](State& state, Word target, unsigned) -> Word {
            Cpu a(state);
            require(target == 0x10437130 && a.r(3) == second && a.r(4) == value && a.r(5) == 122, "List offsets");
            return list;
        };
        auto after = suite.compare(*s, owner::readHistory, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == list, "Read award history");
        if (!value) suite.compare(*s, owner::readHistory, {.reply = service, .stop_at = 1});

        auto empty = input(0x1044e210);
        Cpu(*empty).set(3, value);
        auto unchanged = suite.compare(*empty, owner::emptyMethod, {.repeat_unobserved = true});
        require(unchanged->registers == empty->registers, "No-op virtual method");
    }
}

void archives() {
    for (bool write : {false, true}) for (Word setup : {0u, config}) for (unsigned failure : {0u, 1u, 2u, 3u}) {
        if (failure == 3 && (write || !setup)) continue;
        auto s = input(write ? 0x1044ce60 : 0x1044cc60);
        Cpu c(*s);
        if (write) c.put32(award + 0x24, setup ? list : 0);
        else c.set({{4, setup}, {5, stream}});
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu a(state);
            if (target == (write ? 0x10747cc0u : 0x10747a80u)) {
                require(n <= 2 && a.r(3) == award + 0x24 + 4 * n && a.r(4) == 4 && a.r(5) == 1 && a.r(6) == stream,
                        "One history offset at a time");
                if (failure == n) return 0;
                if (!write) a.put32(a.r(3), n * 100);
                return 1;
            }
            if (target == 0x10773520) {
                require(!write && n == 3 && setup && a.r(3) == 72, "Shortlist on reload");
                return failure == 3 ? 0 : list;
            }
            if (target == 0x10437cc0) {
                require(!write && setup && n == 4 && a.r(3) == list && a.r(4) == config && a.r(5) == stream,
                        "Load the allocated shortlist");
                return 0;
            }
            if (target == 0x104380c0) {
                require(write && n == 3 && a.r(3) == list && a.r(4) == stream, "Save the owned shortlist");
                return 47;
            }
            require(failure, "Unplanned award error");
            if (target == 0x10739890) {
                require(a.r(3) == pool && !a.r(4) && !a.r(5), "Diagnostic source");
                a.put32(a.r(6), 12);
                a.put32(a.r(7), 13);
            } else if (target == 0x1077b720) {
                const Word line = write ? (failure == 1 ? 148 : 155) : (failure == 1 ? 112 : failure == 2 ? 119 : 129);
                require(a.r(3) == message && a.r(8) == line, "Failure location");
            } else if (target == 0x10727890) {
                require(!write && (a.r(3) == title || a.r(3) == description), "Localize the read failure");
                a.put32(a.r(3), a.r(4));
            } else if (target == 0x10769b60) {
                require(a.r(3) == (write ? pool + 0x2bd : title) && a.r(4) == (write ? message : description) &&
                            !a.r(5), "Archive alert");
                a.put32(toc - 0x7bac, running + 1);
            } else require(target == 0x10768810, "Unexpected annual award service");
            return 0x9abcdeff;
        };
        const auto body = write ? owner::save : owner::load;
        auto after = suite.compare(*s, body, {.reply = service, .repeat_unobserved = true});
        Cpu a(*after);
        require(a.u8(running) == !(write && failure), "Clear the old running flag only after a failed write");
        if (!write) {
            require(a.r(3) == !failure && a.u32(award + 0x28) == (failure == 1 ? 61u : 100u) &&
                        a.u32(award + 0x2c) == (failure == 1 || failure == 2 ? 122u : 200u) &&
                        a.u32(award + 0x24) == (setup && !failure ? list : 0u), "Retain partial offsets");
        } else require(a.r(3) == (failure ? 0x9abcdeffu : setup ? 47u : 0u), "Write result");
        if (setup) {
            const unsigned count = failure ? failure + (write ? 4 : 6) : (write ? 3 : 4);
            for (unsigned i = 1; i <= count; ++i) suite.compare(*s, body, {.reply = service, .stop_at = i});
        }
    }
}

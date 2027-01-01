auto create(Word file) {
    auto s = input(0x1044a5d0);
    Cpu c(*s);
    c.set(10, 0x12340102);
    c.put32(stack + 0x38, 0x43210001);
    c.put32(stack + 0x3c, file);
    c.put32(stack + 0x40, 0xda09);
    return s;
}

void lifetime() {
    constexpr Word other = fixture + 0x800;
    for (Word file : {0u, stream}) for (Word receiver : {award, other}) for (Word loaded : {0, 1}) {
        auto s = create(file);
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu c(state);
            if (n == 1) {
                require(target == 0x10435ba0 && c.r(3) == award && c.r(10) == file &&
                            c.u32(c.sp() + 0x38) == 9, "Base award construction");
                c.put32(stack + 0x18, receiver);
            } else if (n <= 4) {
                constexpr Word date[]{32, 644, 652};
                require(target == 0x10715880 && c.r(3) == receiver + date[n - 2], "Team dates");
            } else if (n == 5 || n == 6) {
                require(c.r(3) == receiver && target == (n == 5 ? 0x1044b160u : 0x1044b220u),
                        "Clear and assign masks before reading");
            } else {
                require(n == 7 && target == 0x1044a730 && c.r(3) == receiver && c.r(4) == file && file,
                        "Restore into receiver");
                c.put32(receiver + 668, 20);
                return loaded;
            }
            return 0;
        };
        auto after = suite.compare(*s, owner::construct, {.reply = service, .repeat_unobserved = true});
        Cpu c(*after);
        require(c.r(3) == receiver && c.u32(receiver) == vtable && c.u8(receiver + 4) == 0 &&
                    c.u8(receiver + 40) == 2 && c.u8(receiver + 676) == 1 && c.u8(receiver + 664) == 3 &&
                    c.u32(receiver + 668) == (file ? 20 : Word(-1)) && c.u32(receiver + 672) == Word(-1),
                "Even a failed load keeps the partly restored award");
        if (file && !loaded && receiver == other)
            for (unsigned i = 1; i <= 7; ++i) suite.compare(*s, owner::construct, {.reply = service, .stop_at = i});
    }
    for (Word object : {0u, award}) for (Word destroy : {0u, 1u, 0xffffu, 0x10000u, 0x10001u}) {
        auto s = input(0x1044a6d0);
        Cpu(*s).set({{3, object}, {4, destroy}});
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu c(state);
            require(object && c.r(3) == object && c.u32(object) == vtable, "Reset the table before destruction");
            if (n == 1) require(target == 0x10435c00 && !c.r(4), "Base destructor");
            else require(target == 0x107735a0 && std::int16_t(destroy) > 0, "Delete only for a positive flag");
            return 0;
        };
        auto result = suite.compare(*s, owner::destroy, {.reply = service, .repeat_unobserved = true});
        require(Cpu(*result).r(3) == object, "Destructor receiver");
        if (object && destroy == 1)
            for (unsigned i : {1, 2}) suite.compare(*s, owner::destroy, {.reply = service, .stop_at = i});
    }
}

void archives() {
    constexpr Word offsets[]{32, 84, 664, 668, 672}, sizes[]{8, 580, 1, 4, 4};
    for (bool write : {false, true}) for (unsigned failure = 0; failure <= 5; ++failure) {
        auto s = input(write ? 0x1044aa30 : 0x1044a730);
        const auto fn = write ? owner::save : owner::load;
        for (Word i = 0; i < 680; ++i) Cpu(*s).put8(award + i, 0xda);
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu c(state);
            if (target == (write ? 0x10747cc0u : 0x10747a80u)) {
                require(n <= 5 && c.r(3) == award + offsets[n - 1] && c.r(4) == sizes[n - 1] &&
                            c.r(5) == 1 && c.r(6) == stream, "Field order and width");
                if (failure == n) return n % 2 ? 0 : 2;
                for (Word i = 0; i < c.r(4); ++i) {
                    if (write) require(c.u8(c.r(3) + i) == 0xda, "Archive padding");
                    else c.put8(c.r(3) + i, n);
                }
                return 1;
            }
            require(failure && n > failure, "Alert only on failed transfer");
            if (target == 0x1077b720)
                require(c.r(3) == message && c.r(8) == (write ? 150 : 105) + 7 * (failure - 1), "Diagnostic site");
            if (target == 0x10727890)
                require(!write && (c.r(3) == title || c.r(3) == description), "Read alert localization");
            return 0xff123456;
        };
        auto result = suite.compare(*s, fn, {.reply = service, .repeat_unobserved = true});
        Cpu c(*result);
        require(c.u8(running) == !(write && failure) && c.r(3) == (!failure ? 1u : write ? 0xff123456u : 0u),
                "Read or write failure policy");
        for (Word i = 0; i < 5; ++i)
            require(c.u8(award + offsets[i] + sizes[i] - 1) == (!write && (!failure || i + 1 < failure) ? i + 1 : 0xda),
                    "Do not roll back a partial read");
        for (Word at : {40, 42, 83, 665, 666, 667, 676}) require(c.u8(award + at) == 0xda, "Excluded byte");
        const unsigned stop = failure ? failure + (write ? 4 : 6) : 5;
        for (unsigned i = failure + 1; i <= stop; ++i) suite.compare(*s, fn, {.reply = service, .stop_at = i});
    }
}

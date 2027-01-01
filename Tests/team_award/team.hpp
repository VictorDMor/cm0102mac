void team() {
    const Reply position = [](State& s, Word entry, unsigned ordinal) -> Word {
        Cpu c(s);
        require(entry == 0x10111310 && c.r(3) == stream && c.r(4) == ordinal - 1 && c.r(6) == 0 && ordinal <= 11,
                "Exactly eleven pitch positions");
        c.put16(stream + 2 * (ordinal - 1), c.r(5));
        return 321;
    };
    for (Word shape : {0, 1, 2, 3, 4, 127, 128, 255}) {
        auto s = input(0x1044b220);
        Cpu(*s).put8(award + 0x2a4, shape);
        auto masks = suite.compare(*s, owner::setPositions, {.repeat_unobserved = true});
        Cpu c(*masks);
        require(c.u16(award + 42) == 1 && c.u16(award + 64) == 1 && c.u16(award + 80) == 4, "Bench masks");
        s->pc = 0x1044bce0;
        auto layout = suite.compare(*s, owner::showFormation, {.reply = position, .repeat_unobserved = true});
        if (shape == 0)
            require(c.u16(award + 48) == 0x204 && c.u16(award + 50) == 0x204 &&
                        Cpu(*layout).u16(stream + 6) == 0x104 && Cpu(*layout).u16(stream + 8) == 0x404,
                    "Centre backs share eligibility but not pitch locations");
        if (shape <= 3)
            for (unsigned stop = 1; stop <= 11; ++stop)
                suite.compare(*s, owner::showFormation, {.reply = position, .stop_at = stop});
    }
    for (Word mask : {0, 1, 2, 8, 32, 64, 128, 0x800, 0xc0, 0x840, 0x8c0, 0xaaa, 0x8000, 0xffff}) {
        auto s = input(0x1044b0e0);
        Cpu(*s).put16(stream, mask);
        auto expanded = suite.compare(*s, owner::broaden, {.repeat_unobserved = true});
        const Word expected = mask | (mask & 2 ? 4 : 0) | (mask & 40 ? 16 : 0) |
                              ((mask & 64) && (mask & 0x880) ? 0x200 : 0);
        require(Cpu(*expanded).u16(stream) == expected, "Equivalent positions");
    }
    {
        auto s = input(0x1044b160);
        for (Word i = 0; i < 20; ++i) Cpu(*s).put32(award + 104 + 28 * i, 0x12345678 + i);
        auto cleared = suite.compare(*s, owner::clear, {.repeat_unobserved = true});
        Cpu c(*cleared);
        for (Word i = 0; i < 20; ++i) {
            const Word row = award + 84 + i * 28;
            require(c.u32(row) == Word(-1) && c.u32(row + 20) == 0x12345678 + i && c.f32(row + 24) == -1.75f,
                    "Reset retains the shirt number and padding");
        }
    }
    {
        auto s = input(0x1044b3d0);
        Cpu c(*s);
        c.set({{5, stream + 8}, {6, stream + 16}});
        for (Word i = 0; i < 3; ++i) c.put64(stream + i * 8, 0xfedc07d103aabbccull + (std::uint64_t(i) << 48));
        suite.compare(*s, owner::setDates, {.repeat_unobserved = true});
        c.set({{4, award + 0x20}, {5, award + 0x284}, {6, award + 0x28c}});
        c.put32(award + 0x20, 0x123407d1);
        suite.compare(*s, owner::setDates, {.repeat_unobserved = true});
    }
    const Reply date = [](State& s, Word entry, unsigned n) -> Word {
        Cpu c(s);
        require(entry == 0x107156b0 && c.r(4) == Word(-1), "Last day for this year");
        c.put16(c.r(3), 364 + (n % 2));
        c.put16(c.r(3) + 2, c.r(5));
        c.put8(c.r(3) + 4, n);
        return c.r(3);
    };
    for (Word length : {0, 1, 10, 127, 128, 255}) {
        auto s = input(0x1044b420);
        Cpu(*s).put8(award + 40, length);
        Cpu(*s).set(4, 2002);
        auto dates = suite.compare(*s, owner::setYears, {.reply = date, .repeat_unobserved = true});
        require(Cpu(*dates).u16(award + 0x286) == 2002 - std::int8_t(length) &&
                    Cpu(*dates).u16(award + 0x28e) == 2002, "Signed period");
        if (length == 1)
            for (unsigned stop : {1u, 2u}) suite.compare(*s, owner::setYears, {.reply = date, .stop_at = stop});
    }
}

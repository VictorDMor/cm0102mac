// Included in the startup checker's fixture namespace.
void clubDefaultCases() {
    constexpr Word clubs = fixture + 0x80000;
    constexpr int ratings[]{0, -1, 1, 499, 500, 2000, 8192, 10500, 32767};
    std::mt19937 random(seed);
    const auto run = [&](int count, Word mode, unsigned stop = 0, bool fault = false) {
        auto s = input(0x1034e550, random());
        s->memory.map(clubs, 0x3000);
        Cpu c(*s);
        c.put32(toc - 0x7b50, cell(-0x7b50));
        c.put32(toc - 0x7be8, cell(-0x7be8));
        c.put32(cell(-0x7b50), count);
        c.put32(cell(-0x7be8), clubs);
        DrawInput::reset(c, mode & 1 ? 0 : 0xfffe, 0, mode & 2 ? 0 : 128);
        c.put16(DrawInput::table + 2, mode & 4 ? 3999 : 127);
        if (fault) c.put32(DrawInput::cursor, 0x26260000);
        for (int i = 0; i < count; ++i) {
            const auto at = clubs + i * 0x248;
            c.put16(at + 0x1ec, ratings[i]);
            c.put8(at + 0x23e, 0xff);
            c.put8(at + 0x240, mode & 8 ? 21 : mode & 4 ? 20 : 255);
            for (unsigned field = 0; field < 3; ++field)
                c.put32(at + 8 + 4 * field, (mode & (16 << field)) ? 2000 + i : i % 2 ? Word(-1) : 0);
        }
        const auto reply = [&](State& state, Word target, unsigned) -> Word {
            Cpu cpu(state);
            const auto club = cpu.r(24);
            switch (target) {
            case 0x1077dcd0: {
                const auto name = cpu.r(4) - pool;
                require(cpu.r(3) == club + 0x1ee && (name == 0x1e09 || name == 0x1e12) &&
                            cpu.r(5) == 6, "Club prefix test");
                if (mode == 127 && cpu.r(23) == 2) cpu.put32(cell(-0x7b50), 3);
                return cpu.r(23) % 3 == Word(name == 0x1e12) ? 0 : Word(-1);
            }
            case 0x1077b770:
                require(cpu.u32(DrawInput::cursor) == DrawInput::table, "Club defaults refill");
                return 0x10030 + cpu.r(23);
            case 0x100c7d00:
                require(cpu.r(3) == club && cpu.u8(club + 0x23e) == (cpu.r(23) % 3 == 2),
                        "Club range and status");
                if (mode & 128) cpu.put16(club + 0x1ec, Word(1500 + (cpu.lr() & 255)));
                return mode & 1 ? 0x180 : 0x100;
            default: throw std::runtime_error("Unexpected club default service " + hex_address(target));
            }
        };
        check_return(suite, *s, setup_start::initializeClubDefaults, reply, stop, fault);
    };
    run(0, 0);
    run(-1, 0);
    for (Word mode = 0; mode < 128; ++mode) run(9, mode);
    run(9, 128);
    run(9, 129);
    for (unsigned stop : {1u, 2u, 4u, 6u, 7u, 11u}) run(9, 2, stop);
    run(9, 0, 0, true);
}

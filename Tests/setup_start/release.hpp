// Included in the startup checker's fixture namespace.
void releaseCases() {
    constexpr int slots[]{
        -0x7420, -0x7b94, -0x7978, -0x79f0, -0x7ad4, -0x7afc, -0x7a6c, -0x7aa4,
        -0x7a7c, -0x7bb4, -0x7b40, -0x7ba0, -0x7ba4, -0x7b24, -0x7484, -0x7440, -0x742c,
        -0x7b54, -0x7a64, -0x7b20, -0x7a48, -0x62e0, -0x7b48, -0x7b4c, -0x7b3c, -0x7424,
        -0x7a60, -0x7a54, -0x7b1c, -0x7bf0, -0x7a98, -0x7b34, -0x7b7c, -0x7ab8, -0x7b9c,
        -0x7984, -0x765c, -0x7458, -0x7454, -0x7b28, -0x7428, -0x7444, -0x7aac, -0x7570, -0x7580};
    constexpr Word objects = fixture + 0x4000, other = fixture + 0x5300;
    std::mt19937 random(seed);
    const auto run = [&](Word reset, std::uint64_t mask, bool move, unsigned stop = 0, int fault = 0) {
        auto s = input(0x1034dea0, random());
        Cpu c(*s);
        c.set(3, reset);
        for (int slot : {-0x7b80, -0x79ec, -0x79e4, -0x63c0}) {
            c.put32(toc + slot, cell(slot));
            c.put8(cell(slot), 0x80);
        }
        for (unsigned i = 0; i < std::size(slots); ++i) {
            const auto at = objects + 32 * i;
            c.put32(toc + slots[i], cell(slots[i]));
            c.put32(cell(slots[i]), (mask >> i) & 1 ? at : 0);
            c.put32(at, at + 8);
            c.put32(at + 16, 0xabcd0000 + i);
        }
        if (fault) c.put32(cell(fault), 0x26660000);
        unsigned resetCalls{}, dates{}, methods{};
        const auto reply = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            switch (target) {
            case 0x1073f4e0:
                require(n == 1 && cpu.r(3) == manager, "Release screen history");
                if (move) {
                    cpu.put32(toc - 0x7420, other);
                    cpu.put32(other, 0x98765432);
                }
                break;
            case 0x1073c4e0:
                ++resetCalls;
                require(n == 2 && cpu.r(3) == manager && std::int8_t(reset), "Release screen reset");
                break;
            case 0x101fee90:
            case 0x10354e60:
            case 0x10191e20:
            case 0x100a4e50: break;
            case 0x10747260:
                require(cpu.r(3) == pool + 0x1246, "Temporary file mask");
                break;
            case 0x107158a0:
                ++dates;
                require(cpu.r(3) == cell(-0x7b80) && cpu.r(4) == 1 && !cpu.r(5) && cpu.r(6) == 2001 &&
                            cpu.r(7) == Word(-1), "World reset date");
                if (!move) for (int slot : slots) require(!cpu.u32(cell(slot)), "Stale service");
                break;
            case 0x10781320:
                ++methods;
                require(cpu.r(12) == cpu.u32(cpu.u32(cpu.r(3)) + 8), "Virtual service release");
                cpu.put32(cpu.sp() + 0x14, toc);
                [[fallthrough]];
            default: {
                const auto i = (cpu.r(3) - objects) / 32;
                require(i < std::size(slots) && cpu.u32(cell(slots[i])) == cpu.r(3), "Release after clear");
                if (target != 0x10775170 && target != 0x107735a0)
                    require(cpu.r(4) == 1, "World destructor flag");
                if (move) {
                    const auto destination = other + 4 + 4 * i;
                    cpu.put32(destination, 0xff00);
                    cpu.put32(toc + slots[i], destination);
                }
            }
            }
            return 0xf0f00000 + n;
        };
        check_return(suite, *s, setup_start::releaseWorld, reply, stop, fault != 0);
        if (!stop && !fault)
            require(dates == 2 && resetCalls == 2 * (std::int8_t(reset) != 0) &&
                        methods == 2 * (((mask >> 17) & 1) + ((mask >> 31) & 1)), "World release lifecycle");
    };
    constexpr std::uint64_t all = (1ull << std::size(slots)) - 1;
    for (auto reset : {0u, 1u, 0x100u, 0x180u}) {
        for (auto mask : std::array<std::uint64_t, 5>{0, all, 0x555555555555, 0xaaaaaaaaaaaa, random()})
            run(reset, mask, false);
        run(reset, all, true);
    }
    for (unsigned i = 0; i < std::size(slots); ++i) run(i % 2, 1ull << i, false);
    for (unsigned stop = 1; stop <= 53; ++stop) run(1, all, false, stop);
    for (int slot : {-0x7b54, -0x7b34}) run(0, all, false, 0, slot);
}

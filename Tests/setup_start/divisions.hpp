// Included in the startup checker's fixture namespace.
void selectedDivisionCases() {
    std::mt19937 random(seed);
    constexpr Word nations = fixture + 0x3400, other = fixture + 0x3e00;
    const auto test = [&](unsigned greek, unsigned australian, bool change, unsigned stop = 0) {
        auto s = input(0x10356180, random());
        Cpu c(*s);
        for (int key : {-0x7598, -0x7650, -0x7b98, -0x6a0c, -0x6a10, -0x7a44})
            c.put32(toc + key, cell(key));
        c.put32(cell(-0x7b98), nations);
        c.put32(cell(-0x7598), 1);
        c.put32(cell(-0x7650), 2);
        c.put8(nations + 0x128 + 0x120, greek);
        c.put8(nations + 0x250 + 0x120, australian);
        c.put8(other + 0x250 + 0x120, !australian);
        c.put32(cell(-0x6a0c), 7);
        c.put32(cell(-0x6a10), 9);
        c.put32(cell(-0x7a44), 12);
        unsigned visits = 0;
        check_return(suite, *s, setup_start::sizeSelectedDivisions, [&](State& state, Word target, unsigned index) {
            Cpu cpu(state);
            const Word id = greek && index <= 2 ? (index == 1 ? 7 : change ? 11 : 9) : 12;
            require(target == 0x10356220 && cpu.r(3) == id && cpu.r(4) == 14, "Division sizing order");
            ++visits;
            if (change && index == 1) {
                cpu.put32(cell(-0x6a10), 11);
                cpu.put32(cell(-0x7b98), other);
            }
            return 0x100u + index;
        }, stop);
        if (!stop)
            require(visits == 2 * (2 * bool(greek) + (change && greek ? !australian : bool(australian))),
                    "Selected division count");
    };
    for (Word greek : {0u, 1u, 0x80u, 0xffu})
        for (Word australian : {0u, 2u, 0xffu}) test(greek, australian, false);
    test(1, 0, true);
    test(2, 2, true);
    test(1, 2, false, 2);
}

void divisionCases() {
    constexpr Word clubs = fixture + 0x2000, competitions = fixture + 0x6000;
    constexpr Word home = fixture + 0x6600, target = 2;
    constexpr Word chosen = competitions + target * 0x6c;
    enum Kind : Word { noNation, foreign, vacant, lower, general, weaker, equal, stronger, member };
    std::mt19937 random(seed);
    const auto test = [&](Word requested, std::initializer_list<Kind> list, unsigned boundary = 100,
                          unsigned stop = 0, bool negative = false) {
        auto s = input(0x10356220, random());
        Cpu c(*s);
        for (int key : {-0x7be8, -0x6890, -0x7a0c, -0x7bbc, -0x7b50})
            c.put32(toc + key, cell(key));
        c.put32(cell(-0x7be8), clubs);
        c.put32(cell(-0x6890), 1);
        c.put32(cell(-0x7a0c), 0);
        c.put32(cell(-0x7bbc), competitions);
        c.put32(cell(-0x7b50), negative ? Word(-1) : Word(list.size()));
        c.set({{3, target}, {4, requested}});
        for (Word i = 0; i < 6; ++i) {
            const auto row = competitions + i * 0x6c;
            c.put32(row, i);
            c.put32(row + 8, home);
            c.put16(row + 0x18, i == 3 ? 0x8000 : i == 2 || i == 4 ? 0 : 0x7fff);
        }
        unsigned rows = 0;
        for (auto type : list) {
            const auto club = clubs + rows++ * 0x248;
            c.put32(club + 0x2c, type == noNation ? 0 : type == foreign ? home + 4 : home);
            const Word id = type == lower ? 0 : type == general ? 1 : type == member ? 2 :
                            type == weaker ? 3 : type == equal ? 4 : 5;
            c.put32(club + 0x30, type <= vacant ? 0 : competitions + id * 0x6c);
        }
        check_return(suite, *s, setup_start::sizeDivision, [&](State& state, Word pc, unsigned n) -> Word {
            Cpu cpu(state);
            if (pc == 0x100c7d00) {
                const auto offset = cpu.r(3) - clubs;
                require(!negative && offset % 0x248 == 0 && offset / 0x248 < rows, "Club table traversal");
                return offset / 0x248 == boundary ? 0x180 : 0x100;
            }
            require(pc == 0x1077b720 && cpu.r(3) == cell(-0x7bb8) && cpu.r(5) == chosen + 0x1a,
                    "Division size diagnostic");
            if (cpu.r(4) == pool + 0x2695) {
                require(cpu.r(6) == competitions && cpu.u32(cpu.r(22) + 0x30) == competitions, "Excess club demotion");
            } else {
                require(cpu.r(4) == pool + 0x26be && cpu.r(6) == cpu.r(23) &&
                        cpu.r(7) == Word(std::int16_t(requested)), "Short division diagnostic");
            }
            return n;
        }, stop);
    };
    test(0, {});
    test(1, {});
    test(2, {member}, 100, 0, true);
    test(1, {member, member, member});
    test(2, {member, member});
    test(3, {member, member, member, member, member});
    test(4, {noNation, foreign, stronger, equal, member, vacant, lower, general, weaker});
    test(0x10006, {noNation, foreign, stronger, equal, member, vacant, lower, general, weaker, stronger});
    test(9, {vacant, member, weaker, member, general, equal, stronger});
    test(1, {member, member, member}, 1);
    test(3, {vacant, weaker, member}, 2);
    test(1, {member}, 0);
    for (Word limit : {0u, 0x8000u, 0xffffu, 0x7fffu, 0x80000001u}) test(limit, {member, weaker});
    test(1, {member, member}, 100, 3);
    test(3, {vacant, general, stronger}, 100, 6);
}

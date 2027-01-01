// Included in the startup checker's fixture namespace.
void regionCases() {
    constexpr Word nation = fixture + 0x5800;
    constexpr int keys[] = {-0x7a10, -0x7a1c, -0x7578, -0x7574, -0x757c, -0x7a00, -0x7a18, -0x7a14,
                            -0x7af4, -0x7a28, -0x7510, -0x79fc, -0x75b0, -0x7598, -0x758c, -0x7590,
                            -0x75a8, -0x7514, -0x7504, -0x7594, -0x750c, -0x7b68, -0x7508, -0x7a20,
                            -0x7650, -0x7a24};
    constexpr Word words[] = {0x261b, 0x261f, 0x2628, 0x2630, 0x2637, 0x2646, 0x2652, 0x265b};
    std::mt19937 random(seed);
    const auto test = [&](Word id, unsigned hit, bool prefix = true, unsigned stop = 0) {
        auto s = input(0x103559a0, random());
        Cpu c(*s);
        c.set({{3, nation}, {4, options}});
        c.put32(nation + 0x68, id);
        for (Word i = 0; i < std::size(keys); ++i) {
            c.put32(toc + keys[i], cell(keys[i]));
            c.put32(cell(keys[i]), i);
        }
        unsigned searches = 0;
        check_return(suite, *s, setup_start::matchesRegion, [&](State& state, Word target, unsigned index) {
            Cpu cpu(state);
            require(target == 0x1077dda0 && index <= std::size(words) && cpu.r(3) == options &&
                    cpu.r(4) == pool + words[index - 1], "Auto setup region lookup");
            ++searches;
            return index == hit ? options + !prefix : 0u;
        }, stop);
        if (!stop) require(searches == 2 * ((!hit || (hit == 4 && !prefix)) ? 8 : hit), "Region search count");
    };
    for (unsigned i = 0; i < std::size(keys); ++i)
        test(i, i < 14 ? 4 : i < 17 ? 5 : i < 21 ? 6 : i < 24 ? 7 : 8);
    for (unsigned hit = 0; hit <= 8; ++hit) test(Word(-1), hit, false);
    test(0, 2, false);
    test(1, 3, false);
    test(0, 0, true, 6);
}
void nationalityComparisons() {
    std::mt19937 random(seed);
    constexpr Word left = fixture + 0x5000, right = fixture + 0x5300;
    const auto test = [&](Word a, Word b, Word result, unsigned stop = 0) {
        auto s = input(0x10355c90, random());
        Cpu c(*s);
        c.set({{3, path}, {4, path + 4}});
        c.put32(path, a);
        c.put32(path + 4, b);
        unsigned calls = 0;
        check_return(suite, *s, setup_start::compareNationalities, [&](State& state, Word target, unsigned) {
            Cpu cpu(state);
            require(a && b && target == 0x107465f0 && cpu.r(3) == a + 0xfb && cpu.r(4) == b + 0xfb &&
                    cpu.r(5) == 1 && !cpu.r(6), "Nationality comparison mode");
            ++calls;
            return result;
        }, stop);
        if (!stop) require(calls == 2 * (a && b), "Empty nationality reached name comparison");
    };
    test(0, 0, 0);
    test(left, 0, 0);
    test(0, right, 0);
    test(left, left, 0);
    test(left, right, Word(-19));
    test(right, left, 22);
    test(left, right, 0, 1);
}

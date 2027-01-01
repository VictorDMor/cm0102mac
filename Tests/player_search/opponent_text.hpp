namespace opponent_text {
using namespace owner;
constexpr Word output = fixture + 0x5300, attributes = fixture + 0x5000, items = fixture + 0x5800;
constexpr Word ids = cells + 72, count = cells + 84, table = cells + 88, chosen = cells + 120;
constexpr Word away = clubs + 584, data = staff + 144;
constexpr Word frame = stack - 0x19f0;
constexpr Word targets[] = {0x1030037c, 0x103002ec, 0x103003dc, 0x1030029c,
                            0x1030020c, 0x1030017c, 0x10300128};

void setup(Cpu& c, Word level = 2, Word n = 0) {
    assignment::initialize(c);
    c.put32(toc - 0x5094, table);
    for (Word i = 0; i < 7; ++i) c.put32(table + 4 * i, targets[i]);
    c.set({{3, output}, {4, clubs}, {5, away}, {6, level}, {7, attributes}, {8, n}, {9, items}, {10, ids}});
    c.put32(stack + 56, count);
    c.put16(clubs + 492, 5000);
    c.put16(away + 492, 5500);
    c.put8(clubs + 571, 0xff);
    c.put8(away + 571, 0x84);
    for (Word i = 0; i < 2; ++i) {
        const Word row = items + 28 * i;
        c.put32(row + 4, i + 15);
        for (Word j = 8; j < 20; j += 4) c.put32(row + j, i * 10 + j);
        c.put16(row + 24, 160);
    }
}
Word report(State& s, Word target, unsigned index) {
    Cpu c(s);
    switch (target) {
    case 0x10301470: selectCandidates<0x200>(s, nullptr); return c.r(3);
    case 0x103012d0: selectCandidates<0x400>(s, nullptr); return c.r(3);
    case 0x103013a0: selectCandidates<0x100>(s, nullptr); return c.r(3);
    case 0x100caeb0: c.put32(c.r(4), 17); return 1;
    case 0x100cb590: c.put32(c.r(6), c.r(9)); return 1;
    case 0x10727890:
        if (c.r(3) == frame + 0x61c) c.put32(chosen, c.r(4) - constants - 512);
        return text_traits::format(s, target, index);
    case 0x1077b720: c.put32(c.r(3), c.r(4)); return 6;
    default: return 1;
    }
}

void background() {
    for (Word arg : {3, 4, 5, 9, 10}) {
        auto s = input(0x102ffd00);
        Cpu c(*s);
        setup(c);
        c.set(arg, 0);
        runCase(*s, formatOpponent, report);
    }
    for (Word style = 0; style <= 11; ++style) {
        auto s = input(0x102ffd00);
        Cpu c(*s);
        setup(c);
        c.put32(away + (style % 2 ? 144 : 148), staff);
        if (style != 11) c.put32(staff + 28, data);
        c.put8(data + 67, style);
        c.put8(data + 46, style % 3 * 5 + 5);
        c.put8(data + 51, style / 3 * 5 + 5);
        runCase(*s, formatOpponent, report);
    }
    for (Word level : {0, 1, 2, 3, 4, 5, 6, 7, 255}) {
        for (Word mask = 0; mask < 8; ++mask) {
            auto s = input(0x102ffd00);
            Cpu c(*s);
            setup(c, level);
            c.put16(away + 492, mask & 1 ? 4999 : 5001);
            c.put8(attributes + 11, (mask >> 1) & 1);
            c.put8(attributes + 12, mask & 4 ? -3 : -4);
            runCase(*s, formatOpponent, report);
        }
    }
}

void tactics() {
    for (Word level : {0, 7}) {
        for (Word flags : {0, 1, 2, 3, 4, 5, 6, 7, 16, 32, 128, 512, 2080, 110}) {
            auto s = input(0x102ffd00);
            Cpu c(*s);
            setup(c, level);
            for (Word i = 0; i < 12; ++i) c.put8(attributes + i, (flags >> i) & 1);
            if (flags == 110) c.put16(away + 492, 5000);
            runCase(*s, formatOpponent, report);
        }
    }
}

void combinations() {
    auto exercise = [](Word a, Word b, Word level = 2) {
        auto s = input(0x102ffd00);
        Cpu c(*s);
        setup(c, level, b ? 2 : 1);
        c.put32(items + 20, a);
        c.put32(items + 48, b);
        auto out = runCase(*s, formatOpponent, report);
        Cpu after(*out);
        require(after.u8(count) <= 2, "Opponent links");
    };
    for (Word mask : {0, 0x100, 0x200, 0x400}) exercise(0x40000 | mask, 0, 7);
    exercise(0x1401, 0x4100);
    exercise(0x1401, 0x104);
    exercise(0x401, 0x100);
    exercise(0x100, 0x100);
    exercise(0x200, 0x200);
    exercise(0x3400, 0x401);
    exercise(0x1400, 0x401);
    exercise(0x401, 0x3400);
    exercise(0x401, 0x1400);
    exercise(0x400, 0x1400);
    exercise(0x400, 0x400);
    exercise(0x1400, 0x400);
    exercise(0x200, 0x500);
    for (Word group : {0x100, 0x200, 0x400}) exercise(0, group);
    for (Word mask : {0, 1, 2, 0x1000}) exercise(0x400 | mask, 0x100);
    for (Word mask : {0, 128, 0x80000}) exercise(0x200 | mask, 0);
    exercise(0x401, 0);
    exercise(0x402, 0);
    exercise(0, 0x1400);
    exercise(0x800, 0x400);
    exercise(0x400, 0x300);
    for (Word group : {0x100, 0x200, 0x400}) {
        auto s = input(0x102ffd00);
        Cpu c(*s);
        setup(c, 7, 3);
        for (Word n : {1, 2}) {
            c.put32(items + 28 * n + 4, n + 15);
            c.put32(items + 28 * n + 20, group);
        }
        runCase(*s, formatOpponent, report);
    }
}

void attackers() {
    auto s = input(0x102ffd00);
    Cpu c(*s);
    setup(c, 2, 1);
    for (Word ability : {99, 100, 124, 125, 160, 161}) {
        c.put16(items + 24, ability);
        for (Word mask : {0, 1, 4, 32, 34, 0x80000, 0x400000, 0x1000000, 0x100000, 0x1200000,
                          0x1280000, 0x1080000, 0xa80000, 0x880000, 0x1400000, 0x8000, 0x10000, 0x20000}) {
            c.put32(items + 20, mask | 0x100);
            auto out = runCase(*s, formatOpponent, report);
            require(Cpu(*out).u8(count) == 1 && Cpu(*out).u32(ids) == 15, "Single attacker");
        }
    }
}

void redirect() {
    auto s = input(0x102ffd00);
    Cpu c(*s);
    setup(c, 4);
    bool resumed = false;
    constexpr Word tail = 0x103012b4;
    c.put32(table + 16, tail);
    suite.compare(*s, formatOpponent,
                  {.reply = report, .on_resume = [&](State& state, SemanticDependencyDispatch&, Word target, Word stop) {
                      require(!resumed && target == tail && state.r<4>(guest::reg::ctr) == tail, "Opponent jump");
                      resumed = true;
                      run_until(state, stop);
                  }});
    require(resumed, "Missing opponent continuation");

    setup(c, 7);
    c.put8(attributes + 1, 1);
    c.put8(attributes + 2, 1);
    // The fallback reads the same flags repeatedly. The third choice
    // is reachable with the middle flag set only if they change.
    std::map<State*, unsigned> reads;
    suite.compare(*s, formatOpponent, {.reply = report, .change = [&](State& state, Effects& e, Word at, unsigned) {
        if (at == attributes + 2 && ++reads[&state] == 2) {
            e.mutated = true;
            Cpu(state).put8(attributes, 1);
        }
    }});
}

void check() {
    redirect();
    attackers();
    combinations();
    tactics();
    background();
    auto s = input(0x102ffd00);
    Cpu c(*s);
    setup(c, 2, 1);
    c.put32(items + 20, 0x1400);
    for (Word bit : {0, 1}) {
        c.put32(frame + 0x214, bit);
        auto out = runCase(*s, formatOpponent, report);
        Cpu after(*out);
        require(after.u8(count) == 1 && after.u32(ids) == 15, "One midfielder linked");
        require(after.u32(chosen) == (bit ? 0x7962 : 0x79a9), "Second slot changes the selected phrase");
    }
    suite.compare(*s, formatOpponent, {.reply = report, .change = replace(away + 144, table + 8, targets[6])});
    c.set(10, missing);
    suite.compare(*s, formatOpponent, {.reply = report, .fault = true});
}
} // namespace opponent_text

void supportersChecks() {
    using R = RandomPool;
    auto s = eventInput(0x103865b0);
    Cpu c(*s);
    c.set({{5, team(1)}, {6, 0x400007d0}, {7, 0x5500ff}});
    auto reply = [](State& state, Word target, unsigned i) -> Word {
        Cpu x(state);
        if (target == 0x1077b770) {
            require(x.u32(R::cursor) == R::base, "Supporters pool refill");
            return i == 4 ? 9 : i == 5 ? 1 : 0;
        }
        if (target == 0x100da110 || target == 0x100d95e0) {
            bool club = target == 0x100d95e0;
            require(x.r(3) == (club ? team(1) : person) && x.r(4) == (club ? person : team(1)),
                    "Two separate favourite updates");
            x.put32(active + (club ? 24 : 20), x.r(5));
            return club ? 20 : 10;
        }
        return eventService(state, target, i);
    };
    auto run = [&] {
        return suite.compare(*s, owner::supporters, {.reply = reply, .repeat_unobserved = true});
    };
    R::reset(c, 0, 0);
    c.put16(R::base, 0);
    c.put8(person + 101, 20);
    auto both = run();
    Cpu out(*both);
    const Word info = logged(out, 0, person, 53, 1);
    require(out.u32(info) == 2000 && out.i32(info + 4) == -1 && out.u32(active + 20) == 1 &&
                !out.u32(active + 24) && out.r(3) == 20, "Independent replacement flags");
    for (unsigned n = 1; n <= 8; ++n) suite.compare(*s, owner::supporters, {.reply = reply, .stop_at = n});
    suite.compare(*s, owner::supporters, {.reply = reply, .change = replace(person + 101, R::end, R::base + 20)});
    for (Word loyalty : {0, 1, 10, 19, 20, 21, 22, 127, 128, 255}) {
        c.put8(person + 101, loyalty);
        for (Word salt : {0u, 1u, 99u, 0x80000000u, 0xffffffffu}) {
            R::reset(c, salt);
            auto result = run();
            const Word next = Cpu(*result).u32(R::cursor) - R::base;
            require(next == (loyalty == 21 ? 2u : 4u) || next == (loyalty == 21 ? 6u : 8u), "Draw count");
        }
    }
    // A tie skips both database calls. Raising the comparison draw
    // by one calls both and draws the two replacement flags in order.
    R::reset(c);
    c.put8(person + 101, 19);
    c.put16(R::base + 2, 1);
    c.put16(R::base + 4, 1);
    require(Cpu(*run()).u32(R::cursor) == R::base + 4, "Equal draws");
    c.put16(R::base + 4, 2);
    require(Cpu(*run()).u32(R::cursor) == R::base + 8, "Strictly higher draw");
    c.put32(R::cursor, missing);
    c.put32(R::end, missing + 10);
    suite.compare(*s, owner::supporters, {.reply = reply, .fault = true, .repeat_unobserved = true});
}

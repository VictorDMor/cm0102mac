namespace gathering {
using namespace owner;
constexpr Word who = staff + 112, player = fixture + 0x5000, role = player + 200, contract = role + 200,
               game = role + 300, home = player + 1024, foreign = home + 296, manager = fixture + 0x3000;

void qualities(Cpu& c, Word five, Word two) {
    for (Word attr : {60, 61, 63, 46, 68}) {
        const Word value = std::min(five, 20u);
        c.put8(player + attr, value);
        five -= value;
    }
    c.put8(player + 54, two / 2);
    c.put8(player + 27, two - two / 2);
}
void prepare(Cpu& c, Word end = 512) {
    destinations::prepare(c);
    roster::prepare(c, 0, 3);
    draw::reset(c, 0, end);
    for (Word i = 0; i < 512; i += 2) c.put16(draw::base + i, 0);
    c.put32(toc - 0x5084, 0x108b8df4);
    c.put32(toc - 0x5088, 0x108b8dec);
    c.put32(toc - 0x7b7c, cells + 100);
    c.put32(toc - 0x7b78, cells + 104);
    c.put32(toc - 0x7b40, cells + 108);
    c.put32(toc - 0x7a60, cells + 112);
    c.put32(cells + 100, manager);
    c.put32(cells + 108, manager);
    c.put32(cells + 112, manager);
    c.put32(manager + 2440, contract);
    c.put32(cells + 4, 2);
    c.put32(staff + 28, role);
    c.put8(staff + 103, 0);
    c.put16(role + 36, 0);
    c.put32(object + 400, 3);
    c.put32(clubs + 44, home);
    c.put32(roster::peer, 1);
    c.put32(roster::peer + 44, foreign);
    c.put16(clubs + 492, 1000);
    c.put32(home + 104, 2);
    c.put32(foreign + 104, 3);
    c.put8(home + 280, 1);
    c.put8(foreign + 280, 2);
    c.put32(who + 12, foreign);
    c.put32(who + 20, player);
    c.put32(who + 36, roster::peer);
    c.put16(who + 92, 19);
    c.put8(who + 98, 11);
    c.put16(player + 6, 120);
    c.put32(contract + 4, 1);
    c.put32(game + 28, clubs);
    c.put32(game + 32, roster::peer);
    c.put8(game + 67, -1);
    c.put32(results::table + 12, 1);
    c.put8(stack - 0x1a0 + 294, 0xa7);
    qualities(c, 50, 24);
    const double factors[] = {1.25, 1.15, 1.05, 0.6, 0.8, 0.5, 0.9, 0.25, 0.4, 0.75, 0.5, 0.6};
    for (Word i = 0; i < 12; ++i) c.put_f64(constants + 16 + i * 8, factors[i]);
}

struct Scout {
    Word present = 1, benchmark = 10000, current = 16000, potential = 16000;
    Word job = contract, regen = 0, unavailable = 0, gameCount = 1, next = game;
    Word note = 0, allocation = results::table, known = 10;
    double interested = 1.0;
    bool changeStatus = false;
    Word operator()(State& s, Word target, unsigned index) const {
        Cpu c(s);
        switch (target) {
        case 0x100cbde0: return present;
        case 0x102fd640: return benchmark;
        case 0x10717890: case 0x10717a10:
            c.put16(c.r(3), c.r(5) + 101);
            c.put16(c.r(3) + 2, 2001);
            break;
        case 0x1048b180:
            c.put16(c.r(9), gameCount);
            c.put32(c.r(9) + 4, game);
            return 1;
        case 0x10738e00: {
            const Word cursor = c.u32(c.r(3) + 12);
            c.put32(c.r(3) + 12, 0);
            return cursor ? next : 0;
        }
        case 0x10082f20: return job;
        case 0x102de3c0:
            if (changeStatus) c.put8(who + 98, 16);
            return regen;
        case 0x103f43b0: return unavailable;
        case 0x10211e70: return c.r(7) == 0x1f00 ? potential : current;
        case 0x10369080: c.set_f(1, interested); return 0;
        case 0x100cdef0: return known;
        case 0x1077b770: return 0x12340000;
        default: return roster::Services{.notes = note, .allocation = allocation}(s, target, index);
        }
        return 0;
    }
};

void eligibility() {
    for (unsigned i = 0; i < 23; ++i) {
        auto s = input(0x102ede00);
        Cpu c(*s);
        prepare(c, i % 2 ? 0 : 512);
        Scout scout;
        if (i >= 4 && i <= 9) c.put8(object + 417, 1);
        switch (i) {
        case 0: c.put32(object + 388, -1); break;
        case 1: scout.present = 0; break;
        case 2: c.put32(staff + 36, 0); break;
        case 3: c.put32(cells + 4, 0); break;
        case 4: scout.gameCount = 0; break;
        case 5: c.put8(game + 67, 1); break;
        case 6: c.put32(game + 32, 0); break;
        case 7: c.put32(game + 28, roster::peer); c.put32(who + 36, clubs); break;
        case 8: c.put32(game + 28, roster::peer); c.put8(object + 416, 1); c.put16(who + 92, 25); break;
        case 9: scout.benchmark = 0; break;
        case 10: scout.job = 0; scout.benchmark = 40000; break;
        case 11: c.put32(contract + 4, 0); break;
        case 12: c.put32(who + 20, 0); break;
        case 13: scout.regen = 1; break;
        case 14: scout.changeStatus = true; break;
        case 15: scout.unavailable = 1; break;
        case 16: c.put8(who + 98, 15); scout.note = roster::note; break;
        case 17: c.put8(who + 98, 12); c.put32(object + 504, 0); break;
        case 18: c.put8(who + 98, 13); c.put32(object + 504, 0); scout.allocation = 0; break;
        case 19: scout.interested = 0.39; break;
        case 20: scout.current = 2500; scout.potential = 2500; break;
        case 21: scout.current = 2499; scout.potential = 2501; break;
        case 22: c.put16(who + 92, 35); break;
        }
        auto out = runCase(*s, gather, scout);
        Cpu result(*out);
        const bool ok = i == 3 || i > 6;
        const bool added = (i >= 8 && i <= 10) || (i >= 16 && i <= 18) || i >= 21;
        require(result.r(3) == ok && result.u32(object + 508) == added, "Scan eligibility " + std::to_string(i));
        if (i >= 11 && i <= 15) require(result.u32(draw::cursor) == draw::base, "Early exit consumed RNG");
    }
}

void grades() {
    for (Word five : {24, 25, 29, 30, 39, 40, 44, 45, 50, 51, 65, 66, 75, 76})
        for (Word two : {14, 15, 19, 20, 23, 24, 25, 30, 31}) {
            auto s = input(0x102ede00);
            Cpu c(*s);
            prepare(c);
            qualities(c, five, two);
            runCase(*s, gather, Scout{});
        }
    for (bool future : {true, false}) {
        for (Word score : {2499, 2500, 2501, 4999, 5000, 5001, 7499, 7500, 7501, 9999, 10000, 10001,
                           12499, 12500, 12501, 12749, 12750, 12751, 14749, 14750, 14751}) {
            auto s = input(0x102ede00);
            Cpu c(*s);
            prepare(c);
            Scout scout;
            (future ? scout.potential : scout.current) = score;
            auto out = runCase(*s, gather, scout);
            Cpu result(*out);
            const Word expected = score > 14750 ? 5 : score > (future ? 12500u : 12750u) ? 4 :
                                  score > 7500 ? 3 : score > 5000 ? 2 : score > 2500 ? 1 : 0;
            require(result.u8(results::table + 44 + future) == expected, "Star boundary " + std::to_string(score));
        }
    }
    for (Word age : {19, 20, 24, 25}) for (Word score : {5249, 5250, 6999, 7000}) {
        auto s = input(0x102ede00);
        Cpu c(*s);
        prepare(c);
        c.put8(object + 416, 1);
        c.put16(who + 92, age);
        runCase(*s, gather, Scout{.current = score});
    }
}

void destinations() {
    for (unsigned i = 0; i < 16; ++i) {
        auto s = input(0x102ede00);
        Cpu c(*s);
        prepare(c);
        c.put32(cells + 4, 0);
        c.put32(object + 508, 1);
        c.put32(object + 400, 2);
        c.put8(object + 408, 1);
        c.put32(results::table + 40, 33333);
        if (i >= 4) {
            c.put32(object + 400, -1);
            c.put8(object + 408, -1);
            c.put8(object + 416, 1);
        }
        Scout scout;
        switch (i) {
        case 0: c.put32(who + 36, 0); c.put32(who + 12, 0); break;
        case 1: c.put32(roster::peer + 44, 0); c.put8(object + 408, 2); break;
        case 2: c.put32(roster::peer + 44, home); scout.known = 4000; break;
        case 3: c.put32(roster::peer + 44, home); scout.known = 3999; break;
        case 4: c.put16(who + 92, 20); break;
        case 5: c.put32(who + 36, 0); c.put32(who + 12, 0); break;
        case 6: c.put32(who + 36, 0); c.put32(results::table + 40, 33334); break;
        case 7: c.put32(results::table + 40, 33334); scout.interested = 0.59; break;
        case 8: c.put32(results::table + 40, 33334); scout.interested = 0.6; break;
        case 9: c.put8(foreign + 280, 1); break;
        case 10: c.put8(foreign + 280, 1); scout.interested = 0.59; break;
        case 11: c.put8(object + 416, 0); c.put8(object + 408, 1); break;
        case 12: c.put32(who + 36, 0); c.put32(who + 12, home); break;
        case 13: c.put8(object + 408, 2); break;
        case 14: c.put32(object + 400, 3); break;
        case 15: c.put32(who + 36, 0); c.put32(who + 12, 0); c.put8(object + 408, 1); break;
        }
        auto out = runCase(*s, gather, scout);
        const bool kept = i == 1 || i == 3 || i == 6 || i == 8 || i == 9 || (i >= 12 && i <= 14);
        require(Cpu(*out).u32(object + 508) == kept, "Destination filter " + std::to_string(i));
    }
}

void limits() {
    for (int quality : {-60, -10, 0, 20}) {
        auto s = input(0x102ede00);
        Cpu c(*s);
        prepare(c);
        c.put32(cells + 4, 0);
        c.put32(object + 508, 53);
        for (Word i = 0; i < 53; ++i) {
            c.put32(results::table + i * 48, i);
            c.put32(results::table + i * 48 + 12, 1);
        }
        c.put8(staff + 103, quality);
        c.put16(draw::base + 2, 52);
        auto result = runCase(*s, gather, Scout{});
        const Int expected = quality == -60 ? -2 : quality == -10 ? 50 : 53;
        require(Cpu(*result).i32(object + 508) == expected, "Signed list bound");
    }
    // The first draw wraps. Grow the live result set at this callback,
    // then shrink it during the recursive draw. No 65k-row scan is needed.
    for (bool cap : {false, true}) {
        auto s = input(0x102ede00);
        Cpu c(*s);
        prepare(c, 0);
        c.put32(cells + 4, 0);
        c.put32(object + 508, 1);
        s->memory.map(fixture + 0x10000, 48 * 65536);
        const Reply grow = [cap](State& state, Word target, unsigned i) -> Word {
            Cpu c(state);
            if (target == 0x1077b770 && c.lr() == 0x102ef0d4) {
                c.put32(object + 508, 65536);
                return 0;
            }
            if (target == 0x102ec510) {
                require(c.r(3) == 10, "Scaled draw correction");
                c.put32(object + 508, 1);
                return cap ? 700000 : 3;
            }
            return Scout{}(state, target, i);
        };
        auto result = runCase(*s, gather, grow);
        require(!Cpu(*result).u32(object + 508), "Wide list draw");
    }
}

void check() {
    eligibility();
    grades();
    destinations();
    limits();
    auto s = input(0x102ede00);
    Cpu c(*s);
    prepare(c);
    auto out = runCase(*s, gather, Scout{});
    require(Cpu(*out).u32(object + 508) == 1 && Cpu(*out).u8(results::table + 46) == 0xa7, "Collected player");
    suite.compare(*s, gather, {.reply = Scout{}, .change = replace(who + 98, who + 98, 13, 1)});
    c.set(3, missing);
    suite.compare(*s, gather, {.reply = Scout{}, .fault = true});
}
} // namespace gathering

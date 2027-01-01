// Included in the startup checker's fixture namespace.
struct DrawInput {
    static constexpr Word factors = fixture + 0x1d00, table = fixture + 0x1e00;
    static constexpr Word salt = cell(-0x7b90), cursor = cell(-0x7b84), end = cell(-0x7b88);
    static void reset(Cpu& c, Word value, Word from, Word last) {
        c.put32(toc - 0x4ee4, factors);
        c.put32(toc - 0x7b90, salt);
        c.put32(toc - 0x7b8c, table);
        c.put32(toc - 0x7b88, end);
        c.put32(toc - 0x7b84, cursor);
        c.put32(salt, value);
        c.put32(cursor, table + from);
        c.put32(end, table + last);
        c.put64(factors + 0x10, 0x4330000080000000ull);
        c.put_f64(factors + 0x18, 65535.0);
        for (Word i = 0; i <= 64; ++i) c.put16(table + 2 * i, value == 0x80000000 ? 0 : 0xfff9 - 13 * i);
    }
};

void setupDraws() {
    using Draw = DrawInput;
    const Reply refill = [](State& s, Word target, unsigned n) -> Word {
        require(target == 0x1077b770 && n <= 2 && Cpu(s).u32(Draw::cursor) == Draw::table,
                "Setup pool refill boundary");
        return n == 1 ? 0x87654321 : 0x1234ffff;
    };
    auto s = input(0x10342c80, seed);
    Cpu c(*s);
    const auto run = setup_start::drawSetupIndex;
    for (Word limit : {0u, 1u, 65535u, 65536u, 65537u, 0xffff0000u, 0xffff0001u, ~0u, 0x80000000u,
                       0x7fffffffu, 0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u}) {
        c.set(3, limit);
        for (Word salt : {0u, 1u, 0x10000u, 0x7fffffffu, 0x80000000u, ~0u})
            for (auto [first, last] : {std::pair{0, 128}, {128, 128}, {0, 2}, {0, 0}}) {
                Draw::reset(c, salt, first, last);
                const auto result = suite.compare(*s, run, {.reply = refill, .mutation = true});
                if (!limit) require(Cpu(*result).u32(Draw::cursor) == c.u32(Draw::cursor), "Zero draw moved the cursor");
            }
    }
    c.set(3, 65536);
    Draw::reset(c, 1, 0, 0);
    for (unsigned stop : {1u, 2u}) suite.compare(*s, run, {.reply = refill, .stop_at = stop});
    Draw::reset(c, 1, 0, 128);
    const auto change = [](State& state, Effects& effects, Word at, unsigned) {
        if (at != Draw::table + 4 || effects.mutated) return;
        effects.mutated = true;
        Cpu(state).put32(Draw::salt, 73);
    };
    suite.compare(*s, run, {.reply = refill, .change = change});
    s->wr<1>(1308, 1);
    suite.compare(*s, run, {.reply = refill, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.put_f64(Draw::factors + 0x18, 0);
    s->wr<1>(1304, 1);
    suite.compare(*s, run, {.reply = refill, .trap = Trap::invalid});
    s->wr<1>(1304, 0);
    for (auto divisor : {0.0, -0.0, -1.0, 65535.0, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        c.put_f64(Draw::factors + 0x18, divisor);
        suite.compare(*s, run, {.reply = refill});
    }
    for (auto address : {toc - 0x7b90, toc - 0x7b84, toc - 0x7b88, toc - 0x4ee4, Draw::cursor}) {
        Draw::reset(c, 1, 0, 128);
        c.put32(Draw::end, 0xf0000000);
        c.put32(address, 0x26660000);
        suite.compare(*s, run, {.reply = refill, .fault = true});
    }
}

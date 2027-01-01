struct RandomPool {
    static constexpr Word salt = fixture + 0x12000, end = salt + 4, cursor = salt + 8;
    static constexpr Word factors = salt + 0x100, base = salt + 0x200;
    static void reset(Cpu& c, Word value = 0, Word last = 128) {
        c.put32(toc - 0x4d98, factors);
        c.put32(toc - 0x7b90, salt);
        c.put32(toc - 0x7b8c, base);
        c.put32(toc - 0x7b88, end);
        c.put32(toc - 0x7b84, cursor);
        c.put32(salt, value);
        c.put32(cursor, base);
        c.put32(end, base + last);
        c.put64(factors + 0x18, 0x4330000080000000ull);
        c.put_f64(factors + 0x48, 65535.0);
        for (Word i = 0; i <= 64; ++i) c.put16(base + 2 * i, value == 0x80000000 ? 0 : 0xfff9 - 13 * i);
    }
    static Word refill(State& s, Word target, unsigned n) {
        require(target == 0x1077b770 && Cpu(s).u32(cursor) == base, "Refill starts at the pool base");
        return n == 1 ? 0x87654321 : 0x1234ffff;
    }
};

void drawChecks() {
    using R = RandomPool;
    auto s = input(0x10384e50);
    Cpu c(*s);
    for (Word limit : {0u, 1u, 65535u, 65536u, 65537u, 0xffff0000u, 0xffff0001u, ~0u, 0x80000000u,
                       0x7fffffffu, 0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u}) {
        c.set(3, limit);
        for (Word salt : {0u, 1u, 0x7fffffffu, 0x80000000u, ~0u}) for (Word end : {0, 2, 128}) {
            R::reset(c, salt, end);
            auto result = suite.compare(*s, owner::draw, {.reply = R::refill, .repeat_unobserved = true});
            if (!limit) require(Cpu(*result).u32(R::cursor) == R::base, "Zero range");
        }
    }
    c.set(3, 65536);
    R::reset(c, 1, 0);
    for (unsigned i : {1, 2}) suite.compare(*s, owner::draw, {.reply = R::refill, .stop_at = i});
    R::reset(c, 1);
    suite.compare(*s, owner::draw, {.reply = R::refill, .change = replace(R::base + 4, R::salt, 73)});
    s->wr<1>(1308, 1);
    suite.compare(*s, owner::draw, {.reply = R::refill, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.put_f64(R::factors + 0x48, 0);
    s->wr<1>(1304, 1);
    suite.compare(*s, owner::draw, {.reply = R::refill, .trap = Trap::invalid});
    s->wr<1>(1304, 0);
    for (Word address : {toc - 0x7b90, toc - 0x7b84, toc - 0x7b88, toc - 0x4d98, R::cursor}) {
        R::reset(c);
        c.put32(R::end, missing + 100);
        c.put32(address, missing);
        suite.compare(*s, owner::draw, {.reply = R::refill, .fault = true});
    }
}

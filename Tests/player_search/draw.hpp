namespace draw {
constexpr Word salt = cells + 64, end = salt + 4, cursor = salt + 8, base = fixture + 0xa000;
void reset(Cpu& c, Word initial, Word last) {
    c.put32(toc - 0x507c, constants);
    c.put32(toc - 0x7b90, salt);
    c.put32(toc - 0x7b8c, base);
    c.put32(toc - 0x7b88, end);
    c.put32(toc - 0x7b84, cursor);
    c.put32(salt, initial);
    c.put32(cursor, base);
    c.put32(end, base + last);
    c.put_f64(constants, 65535.0);
    for (Word i = 0; i <= 8; i += 2) c.put16(base + i, initial == 0x80000000 ? 0 : 0xfff9 - 7 * i);
}

void check() {
    auto s = input(0x102ec510);
    Cpu c(*s);
    const Reply refill = [](State& state, Word target, unsigned index) {
        require(target == 0x1077b770 && Cpu(state).u32(cursor) == base, "Search pool rollover");
        return index == 1 ? 0x1234abcd : 0x4567ffff;
    };
    for (Word n : {0u, 1u, 65535u, 65536u, 0xffff0000u, 0xffff0001u, ~0u, 0x80000000u, 0x7fffffffu,
                   0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u, 0x7ffffff0u}) {
        c.set(3, n);
        for (Word seed : {0u, 0x80000000u, 0x7fffffffu, ~0u}) for (Word last : {0, 2, 8}) {
            reset(c, seed, last);
            auto out = runCase(*s, owner::draw, refill);
            if (!n) require(Cpu(*out).u32(cursor) == base, "Zero draw consumed a sample");
        }
    }
    reset(c, 1, 8);
    c.set(3, 65536);
    suite.compare(*s, owner::draw, {.reply = refill, .change = replace(base + 4, salt, 73)});
    s->wr<1>(1308, 1);
    suite.compare(*s, owner::draw, {.reply = refill, .trap = Trap::inexact});
    s->wr<1>(1308, 0);
    c.put_f64(constants, 0);
    s->wr<1>(1304, 1);
    suite.compare(*s, owner::draw, {.reply = refill, .trap = Trap::invalid});
    s->wr<1>(1304, 0);
    for (Word at : {toc - 0x7b90, toc - 0x7b84, toc - 0x7b88, toc - 0x507c, cursor}) {
        reset(c, 0, 8);
        c.put32(end, missing + 16);
        c.put32(at, missing);
        suite.compare(*s, owner::draw, {.reply = refill, .fault = true});
    }
}
} // namespace draw

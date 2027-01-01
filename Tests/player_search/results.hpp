namespace results {
using namespace owner;
constexpr Word table = object + 0x800, regens = cells + 44, today = cells + 48;

void initialize(Cpu& c, Word count) {
    assignment::initialize(c);
    c.put32(toc - 0x7b28, regens);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x5080, 0x108b8dfc);
    c.put32(regens, clubs);
    c.put32(today, 0x009207d1);
    c.put8(today + 4, 1);
    c.put32(object + 0x1f4, table);
    c.put32(object + 0x1f8, 5);
    c.put32(object + 0x1fc, count);
    for (Word i = 0; i < 4; ++i) {
        const Word at = table + 48 * i;
        for (Word j = 0; j < 48; j += 4) c.put32(at + j, random());
        c.put32(at + 12, i);
        c.put8(at + 32, 0);
    }
}

void lookup() {
    auto s = input(0x102ed1f0);
    Cpu c(*s);
    for (unsigned i = 0; i <= 4; ++i) {
        initialize(c, i == 1 ? 0 : 4);
        c.set(4, i ? staff : 0);
        c.put8(table + 32, i == 3);
        auto out = runCase(*s, contains, assignment::answer(i == 2 ? 0 : table));
        require(Cpu(*out).r(3) == (i == 4), "Visible result");
    }
    suite.compare(*s, contains, {.reply = assignment::answer(table),
                                 .change = replace(object + 0x1f4, object + 0x1fc, 1)});
    suite.compare(*s, contains, {.reply = assignment::answer(missing), .fault = true});
}

void compact() {
    auto s = input(0x102ef850);
    Cpu c(*s);
    for (Word n : {0, 1, 4}) {
        initialize(c, n);
        c.put8(table + 32, 2);
        c.put8(table + 3 * 48 + 32, 2);
        auto out = runCase(*s, removeMarked, assignment::answer(1));
        Cpu result(*out);
        require(result.u32(object + 0x1fc) == (n == 4 ? 2 : 0), "Revisit moved row");
        if (n == 4) require(result.u32(table + 12) == 2 && result.u8(table + 21) == c.u8(table + 21),
                            "Removed result padding");
    }
    suite.compare(*s, removeMarked, {.reply = assignment::answer(1), .change = replace(table + 32, table + 80, 2, 1)});
    c.put32(object + 0x1f4, missing);
    suite.compare(*s, removeMarked, {.fault = true});
}

void rebind() {
    auto s = input(0x102efcb0);
    Cpu c(*s);
    for (unsigned i = 0; i <= 24; ++i) {
        initialize(c, !i ? 0 : i == 2 ? 2 : 1);
        const bool scan = i >= 13;
        c.set(4, scan);
        c.put32(cells + 4, scan ? 2 : 18);
        c.put32(table + 12, i == 1 ? Word(-1) : i == 2 ? 2 : 0);
        c.put8(object + 13, i <= 5 || i == 11 || (scan && i <= 16) || i == 24 ? 1 : 3);
        for (Word j = 0; j < 2; ++j) {
            c.put32(staff + j * 112 + 20, i == 4 || i == 14 ? 0 : clubs);
            c.put32(staff + j * 112 + 28, i == 6 || i == 17 ? 0 : clubs);
            c.put8(staff + j * 112 + 98, i == 7 || i == 18 ? 1 : i == 8 || i == 19 ? 3 : 4);
        }
        const Reply reply = [=](State&, Word target, unsigned call) {
            if (target == 0x100cbde0) return Word(i != 3 && i != 13 && (i != 24 || call > 1));
            if (target == 0x102de3c0) return Word(i == 9 || i == 20 ? 2 : 1);
            return 0u;
        };
        auto out = runCase(*s, refresh, reply);
        if (i == 24) require(Cpu(*out).u32(table + 12) == 1 && Cpu(*out).u32(table + 24) == 0x009207d1,
                             "Staff rebinding and date");
    }
    suite.compare(*s, refresh, {.reply = assignment::answer(1),
                                .change = replace(table + 12, cells + 4, 0)});
    c.put32(object + 0x1f4, missing);
    suite.compare(*s, refresh, {.fault = true});
}

void check() {
    lookup();
    compact();
    rebind();
}
} // namespace results

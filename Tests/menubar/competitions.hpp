namespace competition {
using namespace owner;
using namespace lists;
constexpr Word awards = fixture + 0x4000, title = fixture + 0x5000, table = fixture + 0x6000,
               cup = table + 64, today = cells + 256, running = cells + 320;
Reply menusFor(Word groups, bool award, bool lose, bool visible) {
    return [=](State& s, Word callee, unsigned index) -> Word {
        Cpu c(s);
        if (callee == 0x104371d0) return award ? title : 0;
        if (callee == 0x107198c0 && c.lr() == 0x102a9ad8 && lose)
            c.put32(calendar + 2 * 76 + 16, 0);
        if (callee == 0x10719740 && c.lr() == 0x102a9ef0) {
            require(c.u32(c.sp() + 92) == object, "Listed competition");
            c.put32(cells + 208, c.u32(cells + 208) + 1);
            require(visible, "Retired cup in menu");
        }
        return menus(groups)(s, callee, index);
    };
}
void check() {
    auto s = base(0x102a97b0);
    Cpu c(*s);
    c.put32(toc - 0x7ba8, temporary + 512);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    c.put32(toc - 0x7bb4, cells + 128);
    c.put32(cells + 128, awards);
    c.put32(awards + 8, awards + 64);
    for (Word i = 0; i < 3; ++i) c.put32(awards + 64 + i * 4, title);
    c.put32(title + 4, title + 8);
    c.put32(title + 8, title + 12);
    c.put32(title + 20, object);
    c.put32(toc - 0x5cc0, 0x12345678);
    c.put32(toc - 0x7b80, today);
    c.put16(today, 10);
    c.put16(calendar + 2 * 76 + 22, 100);
    c.put32(table, cup);
    c.put32(cup, 0x12345678);
    c.put32(cup + 4, object);
    c.put16(cup + 64, 1997);
    for (Word i = 0; i < 8; ++i) {
        const Word row = calendar + 76 * i;
        c.put32(row, i == 4 ? staff + 800 : i == 5 ? staff : i == 6 ? staff + 400 : 0);
        c.put32(row + 12, 2);
        c.put32(row + 16, table);
    }
    c.put32(calendar + 3 * 76 + 4, staff);
    c.put16(today + 2, 1998);
    for (Word n : {0u, 1u, 2u}) {
        auto out = runCase(*s, competitions, menusFor(n, n == 2, n == 0, true));
        Cpu result(*out);
        require(result.u32(cells + 208) == (n ? 6u : 5u) && !result.u8(running), "Menu and missing country");
    }
    c.put16(today + 2, 1999);
    auto after = runCase(*s, competitions, menusFor(1, false, false, false));
    require(!Cpu(*after).u32(cells + 208), "Hidden after 1998");
    c.put32(cup, 24);
    suite.compare(*s, competitions, {.reply = menusFor(2, true, false, true),
                                     .change = replace(order, calendar + 16, 0)});
    c.put32(table, missing);
    suite.compare(*s, competitions, {.reply = menusFor(2, true, false, true), .fault = true});
}
} // namespace competition

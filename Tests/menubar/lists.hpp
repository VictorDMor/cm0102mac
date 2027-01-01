namespace lists {
using namespace owner;
constexpr Word order = fixture + 0xb000, calendar = fixture + 0xc000, temporary = fixture + 0xe000;
std::unique_ptr<State> base(Word root) {
    auto s = input(root);
    Cpu c(*s);
    c.set({{4, 0x317}, {5, 0}});
    c.put32(toc - 0x7bb8, temporary);
    c.put32(toc - 0x7b44, calendar);
    c.put32(toc - 0x7520, cells + 24);
    c.put32(toc - 0x7524, cells + 28);
    c.put32(toc - 0x5154, 0x108b8d0c);
    c.put32(cells + 24, staff);
    c.put32(cells + 28, 3);
    for (Word slot : {0x7bcc, 0x7bd4, 0x7bc8, 0x7bd0, 0x7bd8}) {
        c.put32(toc - slot, cells + 80 + (slot & 31));
        c.put16(cells + 80 + (slot & 31), slot);
    }
    c.put32(directory + 704 + 36, fixture + 0x5000);
    for (Word i = 0; i < 34; ++i) c.put8(order + i, i);
    for (Word i = 0; i < 3; ++i) {
        c.put32(calendar + i * 76, staff + 400 * i);
        c.put8(staff + 400 * i + 288, i != 2);
    }
    return s;
}

Reply menus(Word count) {
    return [=](State& s, Word target, unsigned index) -> Word {
        Cpu c(s);
        if (target == 0x10192f30) return order;
        if (target == 0x101933f0) return count;
        if (target == 0x101934f0) return 5;
        if (target == 0x10768300 && c.r(5) == 1 && c.r(4) == 3) {
            require(c.u8(c.r(3)) == 0 && c.u8(c.r(3) + 2) == 2, "Region indexes");
            c.put8(c.r(3), 2);
            c.put8(c.r(3) + 2, 0);
        }
        return 0x1000 + index;
    };
}

void check() {
    {
        auto s = base(0x102a91c0);
        Cpu c(*s);
        runCase(*s, regions, menus(1));
        c.set(5, staff);
        runCase(*s, regions, menus(1));
        c.put32(cells + 24, 0);
        runCase(*s, regions, menus(1));
        c.put32(cells + 28, 0);
        runCase(*s, regions, menus(1));
        suite.compare(*s, regions, {.reply = menus(1), .change = replace(toc - 0x7520, cells + 28, 2)});
        c.put32(toc - 0x7524, missing);
        suite.compare(*s, regions, {.reply = menus(1), .fault = true});
    }
    {
        auto s = base(0x102a9420);
        Cpu c(*s);
        for (Word n : {0u, 1u, 2u, 255u}) {
            c.set(5, (n & 1) ? staff : 0);
            runCase(*s, nations, menus(n));
        }
        suite.compare(*s, nations, {.reply = menus(2), .change = replace(order, calendar, 0)});
        c.put32(toc - 0x7b44, missing);
        suite.compare(*s, nations, {.reply = menus(2), .fault = true});
    }
}
} // namespace lists

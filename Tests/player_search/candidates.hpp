namespace candidates {
using namespace owner;

void compare(Word root, Rewrite fn, Word offset) {
    auto s = input(root);
    Cpu c(*s);
    constexpr Word a = object, b = object + 80;
    for (Word x : {0u, a}) {
        for (Word y : {0u, b}) {
            c.set({{3, x}, {4, y}});
            c.put32(a + offset, 0x80000000);
            c.put32(b + offset, 0x7fffffff);
            runCase(*s, fn);
        }
    }
    c.put32(b + offset, 0x80000000);
    runCase(*s, fn);
    const bool reverse = offset == 12 || !offset;
    suite.compare(*s, fn, {.change = replace((reverse ? b : a) + offset, (reverse ? a : b) + offset, 7)});
    c.set(3, missing);
    suite.compare(*s, fn, {.fault = true});
    c.set({{3, a}, {4, missing}});
    suite.compare(*s, fn, {.fault = true});
}

void select(Word root, Rewrite fn, Word mask) {
    auto s = input(root);
    Cpu c(*s);
    constexpr Word out = object + 256;
    for (Word i = 0; i < 6; ++i) {
        c.put32(object + i * 28 + 4, std::array<Word, 6>{Word(-1), 9, 2, 3, 8, 0}[i]);
        c.put32(object + i * 28 + 20, i == 2 ? mask | 0x40000 : i == 3 ? 0 : mask);
        c.put16(object + i * 28 + 24, 0xabcd);
        c.put16(out + i * 28 + 26, 0xfedc);
    }
    c.set({{4, object}, {5, 1}, {6, out}});
    for (Word n : {0u, 0xffu, 0x106u}) {
        c.set(3, n);
        auto result = runCase(*s, fn);
        Cpu actual(*result);
        require(actual.r(3) == (n == 0x106 ? 2 : 0), "Candidate selection");
        if (n == 0x106) require(actual.u32(out + 4) == 8 && actual.u32(out + 28 + 4) == 0 &&
                               actual.u32(out + 24) == 0xabcdfedc, "Candidate copy width");
    }
    suite.compare(*s, fn, {.change = replace(object + 4, cells + 4, 0)});
    c.set(6, object + 4 * 28 + 4);
    runCase(*s, fn);
    c.set(6, missing);
    suite.compare(*s, fn, {.fault = true});
    c.set(5, 0);
    runCase(*s, fn);
    c.set(4, 0);
    runCase(*s, fn);
}

void check() {
    compare(0x102fdc90, compareItems<Key::id>, 12);
    compare(0x102fdcc0, compareItems<Key::firstScore>, 36);
    compare(0x102fdcf0, compareItems<Key::secondScore>, 40);
    compare(0x102ffcb0, compareItems<Key::pair>, 0);
    select(0x103012d0, selectCandidates<0x400>, 0x400);
    select(0x103013a0, selectCandidates<0x100>, 0x100);
    select(0x10301470, selectCandidates<0x200>, 0x200);
}
} // namespace candidates

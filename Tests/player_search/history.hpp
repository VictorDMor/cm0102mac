namespace history {
using namespace owner;

void clearing() {
    auto s = input(0x102feaf0);
    Cpu c(*s);
    c.set({{4, object}, {5, 0}});
    runCase(*s, clearHistory);
    c.set(5, staff);
    c.put32(staff, 19);
    runCase(*s, clearHistory);
    suite.compare(*s, clearHistory, {.change = replace(staff, object + 4, 0xffffffff)});
    c.set(4, missing);
    suite.compare(*s, clearHistory, {.fault = true});
}

void prune() {
    auto s = input(0x102feb20);
    Cpu c(*s);
    c.put32(object, 37);
    for (Word i = 0; i < 50; ++i) c.put32(object + 4 + i * 452, i < 4 ? i : Word(-1));
    c.put32(staff, 8);
    c.put32(staff + 2 * 112 + 36, clubs);
    c.put32(staff + 3 * 112 + 36, clubs + 16);
    c.put32(clubs, 37);
    c.put32(clubs + 16, 38);
    auto out = runCase(*s, pruneHistory);
    Cpu result(*out);
    for (Word i = 0; i < 4; ++i)
        require(result.u32(object + 4 + i * 452) == (i % 2 ? Word(-1) : i), "Stale history");
    suite.compare(*s, pruneHistory, {.change = replace(object + 4, object, 38)});
    c.put32(cells, 0);
    suite.compare(*s, pruneHistory, {.fault = true});
    // A zero staff address still reads the club field. Give the low
    // page a mapping, with no populated staff entries after this one.
    s->memory.map(0, 0x1000);
    runCase(*s, pruneHistory);
}

void sum(Word root, Rewrite fn) {
    auto s = input(root);
    Cpu c(*s);
    c.put8(object + 448, 9);
    for (Word i = 0; i < 10; ++i) c.put8(object + 31 + 44 * i, 251 - i);
    for (Word n : {0, 1, 10, 255}) {
        c.put8(object + 449, n);
        auto result = runCase(*s, fn);
        if (n == 10 && root == 0x102fed30) require(Cpu(*result).f(1) == 246.5, "Unsigned mean");
    }
    c.put8(object + 449, 10);
    suite.compare(*s, fn, {.change = replace(object + 449, object + 449, 2, 1)});
    c.set(3, missing);
    suite.compare(*s, fn, {.fault = true});
}

void check() {
    clearing();
    prune();
    auto s = input(0x102febc0);
    Cpu c(*s);
    c.put8(object + 448, 9);
    c.put8(object + 449, 4);
    for (Word i : {0, 1, 4, 255}) {
        c.set(4, i);
        runCase(*s, observation);
    }
    suite.compare(*s, observation, {.change = replace(object + 449, object + 448, 0, 1)});
    c.set(3, missing);
    suite.compare(*s, observation, {.fault = true});
    sum(0x102fec10, aggregate<26>);
    sum(0x102fec70, aggregate<27>);
    sum(0x102fecd0, aggregate<28>);
    sum(0x102fed30, aggregate<31>);
}
} // namespace history

namespace destinations {
using namespace owner;
constexpr Word home = clubs + 1200, nation = home + 296, location = nation + 296;

void prepare(Cpu& c) {
    assignment::initialize(c);
    c.set({{4, location}, {5, location + 4}, {6, location + 8}, {7, location + 12},
           {8, location + 16}, {9, location + 17}});
    c.put32(toc - 0x7be8, cells + 20);
    c.put32(cells + 20, clubs);
    c.put32(toc - 0x7b1c, cells + 24);
    c.put32(cells + 24, object);
    c.put8(object + 13, 4);
    c.put32(object + 0x184, 0);
    c.put32(staff + 36, clubs);
    c.put32(clubs + 44, home);
    c.put32(clubs + 584 + 44, nation);
    c.put32(nation + 104, 7);
    c.put8(home + 285, 0);
    c.put8(nation + 285, 0);
    c.put8(home + 280, 0);
    c.put8(nation + 280, 5);
    c.put32(object + 0x174, 0);
    for (Word offset : {0x190, 0x194, 0x19c}) c.put32(object + offset, -1);
    c.put8(object + 0x198, -1);
    c.put16(object + 0x1a0, 0);
}

void access(Word root, Rewrite fn) {
    auto s = input(root);
    Cpu c(*s);
    for (unsigned i = 0; i < 12; ++i) {
        prepare(c);
        switch (i) {
        case 0: c.put8(object + 13, 3); break;
        case 1: c.put32(object + 0x184, -1); break;
        case 2: break; // Stale identity.
        case 3: c.put32(object + 0x174, staff); break;
        case 4: c.put32(object + 0x194, 0); break;
        case 5: c.put32(object + 0x190, 7); break;
        case 6: c.put8(object + 0x198, 5); break;
        case 7: c.put32(object + 0x19c, 2); break;
        case 8: c.put8(object + 0x1a0, 1); break;
        case 9: c.put8(object + 0x1a1, 1); break;
        case 10: c.set(4, object + 0x190); c.put32(object + 0x194, 5); break;
        case 11: c.put32(object + 0x190, 0); break;
        }
        auto result = runCase(*s, fn, assignment::answer(i == 2 ? 0 : 1));
        require(Cpu(*result).r(3) == (i >= (fn == clearDestination ? 3u : 4u)), "Destination presence");
    }
    suite.compare(*s, fn, {.reply = assignment::answer(1), .change = replace(object + 13, object + 0x184, 2)});
    c.set(3, missing);
    suite.compare(*s, fn, {.fault = true});
}

void check() {
    access(0x102eca90, clearDestination);
    access(0x102ecbe0, owner::destination);
    auto s = input(0x102f7330);
    Cpu c(*s);
    for (unsigned i = 0; i < 19; ++i) {
        prepare(c);
        c.set(4, nation);
        switch (i) {
        case 0: c.put32(object + 0x184, -1); break;
        case 1: c.put8(object + 13, 2); break;
        case 2: break;
        case 3: c.set(4, 0); break;
        case 4: c.put32(staff + 36, 0); break;
        case 5: c.put32(object + 0x194, 1); break;
        case 6: c.put32(object + 0x194, 0); c.put32(object + 0x190, 7); break;
        case 7: c.put32(object + 0x190, 6); c.put8(object + 0x198, 5); break;
        case 8: c.put8(object + 0x198, 6); c.put8(object + 0x1a0, 1); break;
        case 9: c.put8(object + 0x1a0, 1); c.put8(nation + 280, 255); break;
        case 10: break;
        case 11: c.put8(home + 285, 2); c.put8(nation + 285, 2); break;
        case 12: c.put8(home + 285, 2); c.put8(home + 280, 5); break;
        case 13: c.put8(home + 280, 7); break;
        case 14: case 15: break;
        case 16: c.put8(object + 0x198, 8); break;
        case 17: c.put8(home + 280, 5); break;
        case 18: c.put8(home + 285, 2); break;
        }
        const Reply answer = [=](State&, Word target, unsigned) {
            if (target == 0x100cbde0) return i == 2 ? 0u : 1u;
            if (target == 0x102ecbe0) return (i <= 10 || i == 16) ? 1u : 0u;
            if (target == 0x100cab10) return i == 13 ? 0u : 1u;
            return i == 15 ? 1u : 0u;
        };
        auto out = runCase(*s, coversNation, answer);
        const bool expected = i == 5 || i == 6 || i == 7 || i == 9 || (i >= 11 && i <= 13) ||
                              i == 15 || i == 17;
        require(Cpu(*out).r(3) == expected, "Nation coverage " + std::to_string(i));
    }
    suite.compare(*s, coversNation, {.reply = assignment::answer(1),
                                    .change = replace(object + 0x194, clubs + 584 + 44, home)});
    c.put32(staff + 36, missing);
    suite.compare(*s, coversNation, {.reply = [](State&, Word target, unsigned) { return target == 0x100cbde0; },
                                     .fault = true});
}
} // namespace destinations

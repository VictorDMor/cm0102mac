namespace assignment {
using namespace owner;
constexpr Word other = object + 0x400, running = cells + 28;

void initialize(Cpu& c) {
    c.put32(toc - 0x7450, cells + 8);
    c.put32(cells + 8, 0xa1b2c3d4);
    c.put32(toc - 0x5078, constants + 512);
    c.put32(toc - 0x7ba8, constants + 768);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x7a54, cells + 16);
    c.put32(cells + 16, clubs);
    c.put8(running, 1);
    c.put32(cells + 4, 256);
}

void constructAssignment() {
    auto s = input(0x102eb700);
    Cpu c(*s);
    initialize(c);
    const Reply referenceDate = [](State& s, Word target, unsigned index) {
        Cpu c(s);
        if (target == 0x107156f0) {
            require(c.r(4) == 27 && c.r(5) == 4 && c.r(6) == 1969 && c.r(7) == Word(-1), "Default date");
            c.put16(c.r(3), 0xff00);
            c.put16(c.r(3) + 2, 1969);
            c.put8(c.r(3) + 4, 1);
        }
        return index;
    };
    auto result = runCase(*s, construct, referenceDate);
    Cpu out(*result);
    require(out.u32(object + 0x170) == 0xa1b2c3d4 && out.u32(object + 0x1a8) == 0xff0007b1 &&
            !out.u32(object + 0x174) && out.u8(object + 0x2ac) == 1, "Assignment defaults");
    auto changed = suite.compare(*s, construct, {.reply = referenceDate, .change = replace(cells + 8, stack + 24, other)});
    require(Cpu(*changed).r(3) == other && Cpu(*changed).u32(other + 0x170) == 0xa1b2c3d4, "Reload receiver");
    c.put32(toc - 0x7450, missing);
    suite.compare(*s, construct, {.reply = referenceDate, .fault = true});
}

Reply answer(Word result) {
    return [=](State&, Word, unsigned) { return result; };
}

void destruct(Word root, Rewrite fn) {
    auto s = input(root);
    Cpu c(*s);
    c.put32(toc - 0x6324, clubs);
    for (Word mode : {0u, 0xffffu, 0x10001u}) {
        c.set(4, mode);
        for (Word self : {0u, object}) {
            c.set(3, self);
            c.put32(object + 0x1f4, self);
            c.put32(object + 0x174, self);
            runCase(*s, fn, answer(8));
        }
        if (root == 0x102eb930) {
            c.put32(object + 0x1f4, 0);
            c.put32(object + 0x174, 0);
            runCase(*s, fn, answer(9));
        }
    }
    suite.compare(*s, fn, {.reply = answer(42), .change = replace(stack + 8, stack - 4, 0x12345678)});
    c.set(1, missing);
    suite.compare(*s, fn, {.fault = true});
}

void options(Word root, Rewrite fn) {
    auto s = input(root);
    Cpu c(*s);
    initialize(c);
    for (Word value : {0, 1, 2, 3, 4, 5, 9, 10, 255, 0x101}) {
        c.set(4, value);
        auto out = runCase(*s, fn, answer(0xf7));
        const bool ok = root == 0x102ebad0 ? (value & 255) <= 9 : (value & 255) >= 1 && (value & 255) <= 4;
        require(Cpu(*out).u8(running) == ok && Cpu(*out).r(3) == ok, "Assignment option range");
    }
    c.set(4, 255);
    suite.compare(*s, fn, {.reply = answer(13), .change = replace(toc - 0x7ba8, toc - 0x7bac, running + 1)});
    c.set({{4, 1}, {3, missing}});
    suite.compare(*s, fn, {.fault = true});
}

void scout() {
    auto s = input(0x102eb9b0);
    Cpu c(*s);
    initialize(c);
    c.set(4, 0);
    runCase(*s, setScout, answer(12));
    c.set(4, staff);
    for (Word id : {239, 240, 256, 300}) {
        c.put32(staff, id);
        auto out = runCase(*s, setScout, answer(3));
        require(Cpu(*out).r(3) == (id >= 240), "Last sixteen");
    }
    suite.compare(*s, setScout, {.reply = answer(4), .change = replace(staff, cells + 4, 333)});
    c.set(4, missing);
    suite.compare(*s, setScout, {.fault = true});
}

void names() {
    auto s = input(0x102ebc40);
    Cpu c(*s);
    initialize(c);
    c.put32(object, 3);
    for (Word person : {staff, 0u}) {
        c.set(4, person);
        runCase(*s, scoutName, answer(0));
    }
    suite.compare(*s, scoutName, {.reply = answer(17), .change = replace(object, cells, clubs)});
    c.set(3, missing);
    suite.compare(*s, scoutName, {.fault = true});
    s->pc = 0x102ebcb0;
    c.set(3, object);
    runCase(*s, storePassword, answer(0));
    runCase(*s, storePassword, answer(staff));
    c.put8(staff, 0x80);
    runCase(*s, storePassword, answer(staff));
    suite.compare(*s, storePassword, {.reply = answer(staff), .change = replace(cells + 16, staff, 0)});
    suite.compare(*s, storePassword, {.reply = answer(missing), .fault = true});
}

void subjects() {
    auto s = input(0x102ebd80);
    Cpu c(*s);
    for (Word person : {0u, staff}) {
        c.set(4, person);
        for (Word previous : {0u, staff}) runCase(*s, setSubject, answer(previous));
    }
    suite.compare(*s, setSubject, {.reply = answer(staff), .change = replace(stack + 8, stack - 8, 9)});
    c.set(3, missing);
    suite.compare(*s, setSubject, {.reply = answer(0), .fault = true});
    s->pc = 0x102ebe00;
    c.set(3, object);
    for (Word index : {Word(-1), 3u}) {
        c.put32(object + 0x184, index);
        for (Word ok : {0u, 0x101u}) runCase(*s, subject, answer(ok));
    }
    auto out = suite.compare(*s, subject, {.reply = answer(1), .change = replace(object + 0x178, object + 0x184, 4)});
    require(Cpu(*out).r(3) == staff + 448, "Subject refreshed after lookup");
    c.set(3, missing);
    suite.compare(*s, subject, {.fault = true});
}

void check() {
    constructAssignment();
    destruct(0x102eb8b0, deleteElement<0x102eb8b0>);
    destruct(0x102eb8f0, deleteElement<0x102eb8f0>);
    destruct(0x102eb930, dispose<false>);
    destruct(0x102fe360, dispose<true>);
    scout();
    options(0x102ebad0, setOption<true>);
    options(0x102ebb80, setOption<false>);
    names();
    subjects();
}
} // namespace assignment

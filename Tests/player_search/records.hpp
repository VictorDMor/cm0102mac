namespace records {
using namespace owner;
constexpr Word source = fixture + 0x10000, dest = source + 0x6000, list = cells + 64;

void blocks(Cpu& c) {
    c.s.memory.map(source, 0xc000);
    c.put32(toc - 0x6324, list);
    for (Word i = 0; i < 22604; i += 4) c.put32(source + i, random());
    c.put32(dest + 22604, 0xcafecafe);
    c.put32(dest + 22600, 0x12345678);
}

void move(Cpu& c) {
    const auto bytes = c.s.memory.copy_out(c.r(3), c.r(5));
    c.s.memory.copy_in(c.r(4), bytes);
    c.put32(c.sp() + 20, toc);
    c.set(2, 0x8899);
}

void book(bool copy) {
    auto s = input(copy ? 0x102fe0a0 : 0x102fe0f0);
    Rewrite fn = copy ? copyBook : newBook;
    Cpu c(*s);
    blocks(c);
    c.set({{3, dest}, {4, copy ? source : 7u}});
    const Reply reply = [](State& s, Word target, unsigned) {
        Cpu c(s);
        if (target == 0x1077fc28) {
            require(c.r(3) == source && c.r(4) == dest && c.r(5) == 22604, "History copy range");
            move(c);
        } else {
            require(c.r(2) == toc && c.r(4) == dest && c.r(5) == 4, "History attachment");
        }
        return 0;
    };
    auto result = runCase(*s, fn, reply);
    Cpu out(*result);
    require(out.u32(dest + 22604) == 0xcafecafe && out.r(3) == dest, "History end");
    if (copy) require(result->memory.copy_out(dest, 22604) == s->memory.copy_out(source, 22604), "History bytes");
    else {
        require(out.u32(dest) == 7 && out.u32(dest + 22600) == 0x12345678, "History owner");
        for (Word i = 0; i < 50; ++i) require(out.u32(dest + 4 + i * 452) == Word(-1), "Vacant row");
    }
    suite.compare(*s, fn, {.reply = reply, .change = replace(toc - 0x6324, stack - 4, 0)});
    if (copy) c.set(2, missing);
    else c.set(3, dest + 0x6000 - 40);
    if (copy) {
        const Reply invalid = [](State& s, Word, unsigned) { Cpu c(s); c.put32(c.sp() + 20, missing); return 0; };
        suite.compare(*s, fn, {.reply = invalid, .fault = true});
    } else suite.compare(*s, fn, {.fault = true});
}

void change() {
    auto s = input(0x102f2e00);
    Cpu c(*s);
    for (Word id : {Word(-1), 3u, 4u}) {
        c.set(4, id);
        c.put32(object + 0x194, 3);
        for (Word history : {0u, clubs}) {
            c.put32(object + 0x174, history);
            for (Word allocated : {0u, staff}) runCase(*s, changeClub, assignment::answer(allocated));
        }
    }
    suite.compare(*s, changeClub, {.reply = assignment::answer(staff),
                                   .change = replace(object + 0x174, object + 0x194, 4)});
    c.set(3, missing);
    suite.compare(*s, changeClub, {.fault = true});
}

void reset() {
    auto s = input(0x102efc10);
    Cpu c(*s);
    for (Word id : {Word(-1), 0u}) {
        c.put32(object + 0x194, id);
        for (Word flag : {0x100, 1}) {
            c.set(4, flag);
            for (Word field : {0u, clubs}) {
                c.put32(object + 0x174, field);
                c.put32(object + 0x1f4, field);
                runCase(*s, resetResults, assignment::answer(7));
            }
        }
    }
    suite.compare(*s, resetResults, {.reply = assignment::answer(staff),
                                     .change = replace(object + 0x174, object + 0x174, staff)});
    c.set(3, missing);
    suite.compare(*s, resetResults, {.fault = true});
}

void copy() {
    auto s = input(0x102f7550);
    Cpu c(*s);
    assignment::initialize(c);
    c.set(4, assignment::other);
    const auto actions = [](Word buffer, Word history) -> Reply {
        return [=](State& s, Word target, unsigned) {
            Cpu c(s);
            if (target == 0x1077fc28) move(c);
            if (target == 0x10775130) return buffer;
            if (target == 0x10773520) return history;
            return Word(1);
        };
    };
    for (Word capacity : {0, 1, 2, 3}) {
        const bool empty = !capacity;
        c.put32(object + 0x1f4, empty ? 0 : staff);
        c.put32(object + 0x174, empty ? 0 : staff);
        c.put32(assignment::other + 0x1f4, empty ? 0 : clubs);
        c.put32(assignment::other + 0x174, empty ? 0 : clubs);
        c.put32(assignment::other + 0x1f8, capacity);
        c.put32(assignment::other + 0x1fc, capacity == 3 ? 2 : 0);
        runCase(*s, copyAssignment, actions(capacity == 1 ? 0 : staff, capacity == 2 ? 0 : staff + 512));
    }
    suite.compare(*s, copyAssignment, {.reply = actions(staff, clubs),
                                       .change = replace(object + 0x1f8, object + 0x1fc, 1)});
    c.set(3, missing);
    suite.compare(*s, copyAssignment, {.fault = true});
}

void check() {
    book(false);
    book(true);
    change();
    reset();
    copy();
}
} // namespace records

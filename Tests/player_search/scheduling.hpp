namespace scheduling {
using namespace owner;
constexpr Word competitions = fixture + 0xb000, scheduleTable = competitions + 0x1000, fixtures = scheduleTable + 600;

void setup(Cpu& c, Word limit) {
    destinations::prepare(c);
    draw::reset(c, 17, limit);
    c.put32(toc - 0x7b80, results::today);
    c.put32(toc - 0x7b98, cells + 80);
    c.put32(cells + 80, destinations::home);
    c.put32(toc - 0x7b04, cells + 84);
    c.put32(cells + 84, 2);
    c.put32(toc - 0x7bbc, cells + 88);
    c.put32(cells + 88, competitions);
    c.put32(toc - 0x7b64, cells + 92);
    c.put32(cells + 92, 2);
    c.put32(toc - 0x7b5c, cells + 96);
    c.put32(cells + 96, scheduleTable);
    c.put32(scheduleTable + 4, clubs);
    c.put8(destinations::nation + 277, 0xf6);
    c.put8(competitions + 108 + 106, 0xf1);
    c.put32(fixtures + 12, 0x006707d0);
    c.put32(fixtures + 32, 0x00c807d0);
    c.set({{4, Word(-1)}, {5, 0}, {6, Word(-1)}, {7, 0}, {8, 0}});
}

struct Clock {
    bool found = true;
    Word day = 100, year = 2000;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x100cbde0: return found;
        case 0x1077b770: return 0x12340005;
        case 0x10450ee0:
            require(c.r(3) == clubs, "Competition pointer");
            c.put32(c.r(4), 2);
            return fixtures;
        case 0x10717890:
            c.put16(c.r(3), 100 + c.r(5));
            c.put16(c.r(3) + 2, 2000);
            c.put8(c.r(3) + 4, 1);
            break;
        case 0x107156b0:
            c.put16(c.r(3), c.r(4));
            c.put16(c.r(3) + 2, c.r(5));
            c.put8(c.r(3) + 4, 2);
            break;
        case 0x10717b20:
            require(c.r(4) == object + 444 && c.r(5) == 2, "Two days before the first fixture");
            c.put16(c.r(3), day);
            c.put16(c.r(3) + 2, year);
            c.put8(c.r(3) + 4, 3);
            break;
        case 0x10727890:
            if (c.lr() == 0x102ebfec) require(c.r(5) == Word(-10) && c.r(6) == c.r(5), "Nation label");
            if (c.lr() == 0x102ec1b8) require(c.r(5) == Word(-15) && c.r(6) == c.r(5), "Competition label");
            break;
        default: break;
        }
        return 1;
    }
};

void check() {
    auto s = input(0x102ebe80);
    Cpu c(*s);
    for (unsigned option = 0; option < 11; ++option) for (Word limit : {0, 2}) {
        setup(c, limit);
        Clock clock;
        switch (option) {
        case 0: c.put32(object + 388, -1); break;
        case 1: clock.found = false; break;
        case 2: c.put8(object + 13, 1); break;
        case 3: break;
        case 4: c.set({{4, 1}, {5, 14}, {6, 1}, {7, 1}, {8, 1}}); break;
        case 5: c.set({{4, 2}, {5, 0x10e}, {6, 1}}); break;
        case 6: c.set({{5, 1}, {7, 1}}); break;
        case 7: c.set({{5, 15}, {6, 1}, {7, 1}}); break;
        case 8: c.set({{6, 2}, {7, 0x102}, {8, 1}}); break;
        case 9: c.set({{7, 0x100}, {8, 0x1ff}}); break;
        case 10: c.set(6, 1); clock.day = 110; break;
        }
        auto out = runCase(*s, schedule, clock);
        Cpu result(*out);
        const bool ok = option >= 4, drawUsed = ok && option != 9;
        require(result.r(3) == ok && result.u8(assignment::running) == (ok || option < 2), "Schedule accepted");
        require(result.u32(draw::cursor) == draw::base + (drawUsed ? limit : 0) &&
                result.u32(draw::salt) == (drawUsed && !limit ? 5 : 17), "Schedule draw order");
        if (ok) {
            const Word start = option == 9 ? 101 : option == 10 ? 110 : 101 + (limit ? 0xffeb + 17 : 0xfff9 + 5) % 3;
            require(result.u16(object + 432) == start && result.u8(object + 440) == (option == 9), "Start date");
            require(result.i32(object + 400) == (option == 4 ? 1 : -1) &&
                    result.i8(object + 408) == (option == 5 ? 14 : option == 6 ? 1 : -1) &&
                    result.i32(object + 412) == (option == 7 || option == 10 ? 1 : -1), "Destination priority");
        }
    }
    for (Word year : {1999, 2001}) runCase(*s, schedule, Clock{true, 10, year});
    suite.compare(*s, schedule, {.reply = Clock{}, .change = replace(draw::cursor, draw::end, draw::base)});
    c.set(3, missing);
    suite.compare(*s, schedule, {.fault = true});
}
} // namespace scheduling

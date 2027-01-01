namespace observations {
using namespace owner;
constexpr Word match = fixture + 0xb000, stats = match + 256, history = fixture + 0xd000;
constexpr Word first = stats + 404, away = first + 1636;
Word player(Word n, bool visitor = false) { return (visitor ? away : first) + n * 76; }

void remove() {
    auto s = input(0x102ef990);
    Cpu c(*s);
    for (Word i = 0; i < 5; ++i) {
        results::initialize(c, i == 1 ? 0 : i == 3 ? 1 : 3);
        c.set(4, i ? staff : 0);
        auto out = runCase(*s, removeResult, assignment::answer(i == 2 ? 0 : results::table));
        require(Cpu(*out).r(3) == (i >= 3), "Single result removal");
    }
    suite.compare(*s, removeResult, {.reply = assignment::answer(results::table),
                                    .change = replace(object + 0x1f4, object + 0x1fc, 1)});
    suite.compare(*s, removeResult, {.reply = assignment::answer(missing), .fault = true});
}

void lookup() {
    auto s = input(0x102fe9b0);
    Cpu c(*s);
    assignment::initialize(c);
    c.put32(staff, 24);
    for (Word mode : {0, 1}) {
        c.set({{4, staff}, {5, mode}});
        for (Word slot : {0, 1, 2}) {
            for (Word i = 0; i < 50; ++i)
                c.put32(object + 4 + i * 452, i == 39 && slot == 2 ? 24 : i >= 10 && slot ? -1 : 0);
            auto out = runCase(*s, findHistory, assignment::answer(1));
            const Word expected = slot == 2 ? object + 4 + 39 * 452 : slot && mode ? object + 4 + 10 * 452 : 0;
            require(Cpu(*out).r(3) == expected, "First vacancy or existing history");
        }
    }
    suite.compare(*s, findHistory, {.reply = assignment::answer(1), .change = replace(staff, staff, 0)});
    c.set(4, missing);
    suite.compare(*s, findHistory, {.fault = true});
}

void prepare(Cpu& c, Word side, Word scenario) {
    assignment::initialize(c);
    c.set({{4, match}, {5, stats}});
    c.put32(toc - 0x7be8, cells + 48);
    c.put32(cells + 48, clubs);
    c.put32(toc - 0x7aa8, cells + 52);
    c.put32(toc - 0x7978, cells + 56);
    c.put32(toc - 0x797c, cells + 60);
    c.put32(cells + 52, scenario & 1);
    c.put32(cells + 56, clubs);
    c.put8(cells + 60, scenario != 3);
    c.put32(clubs + 144, scenario ? staff : 0);
    c.put32(object, 0);
    c.put32(match, 0);
    c.put32(match + 12, side ? 7 : 0);
    c.put32(match + 16, side ? 0 : 7);
    c.put8(match + 67, 3);
    c.put8(match + 68, 2);
    c.put16(stats + 78, 90);
    c.put16(history + 4, 0x7fff);
    c.put8(history + 448, 9);
    c.put8(history + 449, scenario == 7 ? 0 : scenario & 1 ? 9 : 10);
    c.put32(staff + 112, 256);
    c.put32(cells, scenario == 6 ? 0 : staff);
    for (Word i = 0; i < 20; ++i) {
        const Word row = player(i, side);
        c.put32(row, i == 7 || (scenario == 6 && i == 8) ? Word(-1) : i == 8 ? 1 : 0);
        c.put32(row + 4, i == 9 ? Word(-1) : i + 1);
        c.put8(row + 50, i == 15 ? -1 : 60);
        c.put8(row + 52, i % 3 == 0 ? 70 : -1);
        c.put8(row + 48, i % 3 == 1 ? 75 : -1);
        c.put8(row + 53, 5 + i);
    }
}

void check() {
    remove();
    lookup();
    auto s = input(0x102fe530);
    Cpu c(*s);
    for (Word scenario = 0; scenario <= 7; ++scenario) {
        const Word side = scenario % 2;
        prepare(c, side, scenario);
        const Reply reply = [=](State& s, Word target, unsigned) {
            Cpu c(s);
            if (target == 0x102fe9b0) return scenario == 1 ? 0 : history;
            if (target == 0x1014c2e0) return Word(scenario != 2);
            if (target == 0x106fdb00) return scenario == 4 ? 0u : staff;
            if (target == 0x10462b80 && scenario == 5 && c.r(15) == player(11, true))
                c.put8(player(11, true) + 50, 255);
            return Word(3);
        };
        auto out = runCase(*s, recordMatch, reply);
        Cpu result(*out);
        if (scenario == 1) require(!result.u8(assignment::running), "History allocation error");
        if (scenario == 0) {
            require(result.u16(history + 4) == 0x800f && result.u8(history + 448) == 5 &&
                    result.u8(history + 449) == 10, "Observation rollover");
            // The final three entrants played until 90, 70 and 75.
            for (Word i = 0; i < 3; ++i) {
                const Word dest = history + (i + 2) * 44;
                require(result.u8(dest + 25) == std::array<Word, 3>{30, 10, 15}[i] &&
                        result.u8(dest + 16) == 3 && result.u8(dest + 17) == 2 &&
                        result.i32(dest + 12) == -7, "Recorded substitute");
            }
        }
    }
    prepare(c, 0, 0);
    suite.compare(*s, recordMatch, {.reply = assignment::answer(history),
                                   .change = replace(history + 448, history + 448, 1, 1)});
    c.set(5, missing);
    suite.compare(*s, recordMatch, {.reply = assignment::answer(history), .fault = true});
}
} // namespace observations

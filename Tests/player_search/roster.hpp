namespace roster {
using namespace owner;
constexpr Word peer = clubs + 584, note = clubs + 1200, incoming = object + 0x400;

void prepare(Cpu& c, Word count, Word capacity) {
    results::initialize(c, count);
    c.put32(object, 0);
    c.put32(object + 0x1f8, capacity);
    c.put32(toc - 0x7440, cells + 32);
    c.put32(cells + 32, note);
    c.put8(note + 276, 11);
    c.put32(staff + 36, clubs);
    c.put32(object + 512, 0);
    c.put32(object + 516, 0x89abcdef);
    c.put32(incoming, 41);
    c.put32(incoming + 12, 1);
    c.put8(incoming + 46, 201);
    c.put8(incoming + 47, 198);
}

struct Services {
    Word duplicate = 0, notes = 0, allocation = results::table, other = peer, flagged = 0;
    Word operator()(State& state, Word target, unsigned) const {
        Cpu c(state);
        switch (target) {
        case 0x100ce320: return other;
        case 0x100d06f0:
            for (Word i = 0; i < 50; ++i)
                c.put32(c.r(4) + i * 4, i < 3 ? staff + (i + 1) * 112 : 0);
            return 1;
        case 0x100d12d0: return flagged;
        case 0x1030d6e0:
            c.put32(c.r(4), 41);
            c.put32(c.r(4) + 12, 1);
            return 1;
        case 0x107751b0:
            require(c.r(4) % 48 == 0 && c.r(4) >= 250 * 48, "Capacity growth");
            return allocation;
        case 0x10775600: return duplicate;
        case 0x10700840: return notes;
        case 0x1076f7d0:
            // Normally does not return. Model recovery with a replacement
            // buffer so the original continuation can complete too.
            c.put32(object + 0x1f4, results::table);
            return 0;
        default: return 1;
        }
    }
};

void person() {
    auto s = input(0x102ed300);
    Cpu c(*s);
    prepare(c, 0, 1);
    for (Word who : {0u, staff}) {
        c.set(4, who);
        for (Word info : {0u, note}) {
            auto out = runCase(*s, addPerson, Services{.notes = info});
            if (who) require(Cpu(*out).u8(stack - 0xb0 + 0x8f) == (info ? 11 : 255), "Note in search result");
        }
    }
    suite.compare(*s, addPerson, {.reply = Services{}, .change = replace(results::today + 4, cells, staff + 112)});
    c.put32(toc - 0x7440, missing);
    suite.compare(*s, addPerson, {.reply = Services{}, .fault = true});
}

void single() {
    auto s = input(0x102ed440);
    Cpu c(*s);
    for (Word i = 0; i <= 5; ++i) {
        prepare(c, i >= 4 ? 1 : 0, i == 1 || i == 2 ? 0 : 4);
        c.set(4, i ? incoming : 0);
        const Services reply{.duplicate = i == 4 ? results::table : 0u, .notes = i == 3 ? note : 0u,
                             .allocation = i == 1 ? 0u : results::table};
        auto out = runCase(*s, putResult, reply);
        Cpu result(*out);
        if (!i) continue;
        const Word pos = results::table + (i == 5 ? 48 : 0);
        require(result.u32(pos) == 41 && result.u8(pos + 46) == 201 &&
                result.u8(pos + 47) == (i == 3 || i == 4 ? 198 : 255), "Append or update");
        require(result.u32(object + 0x1fc) == (i == 5 ? 2 : 1) &&
                result.u32(object + 0x1f8) == (i == 1 || i == 2 ? 250 : 4), "Result count");
    }
    suite.compare(*s, putResult, {.reply = Services{}, .change = replace(object + 0x1fc, object + 0x1f8, 1)});
    c.set(4, missing);
    suite.compare(*s, putResult, {.reply = Services{}, .fault = true});
}

void check() {
    person();
    single();
    auto s = input(0x102ef470);
    Cpu c(*s);
    for (Word i = 0; i < 12; ++i) {
        prepare(c, i == 2 ? 1 : 0, i == 4 || i == 5 ? 0 : 5);
        constexpr Word flags[]{0x4000000, 0, 0, 0, 0x10000000, 0x20000000, 0x30000000, 0,
                               0x10000000, 0x20000000, 0x30000000, 0};
        c.put32(object + 512, flags[i]);
        if (i == 1) c.put32(staff + 36, 0);
        for (Word j = 1; j <= 3; ++j) {
            c.put32(staff + 112 * j + 36, j == 1 ? clubs : j == 2 ? peer : 0);
            c.put8(staff + 112 * j + 106, j == 3 ? 0 : j);
        }
        c.put8(stack - 0x190 + 0x8e, 0xd9);
        const Services reply{.duplicate = i == 2 ? results::table : 0u, .notes = i % 2 ? note : 0u,
                             .allocation = i == 4 ? 0u : results::table, .other = i == 3 ? 0u : peer,
                             .flagged = i >= 4 && i < 8};
        auto out = runCase(*s, addRoster, reply);
        Cpu result(*out);
        const Word n = result.u32(object + 0x1fc);
        require(n == std::array<Word, 12>{0, 0, 1, 3, 2, 2, 1, 3, 2, 2, 1, 3}[i], "Roster flags");
        if (i >= 3) require(result.u8(results::table + 46) == 0xd9, "Stack byte in result");
    }
    suite.compare(*s, addRoster, {.reply = Services{}, .change = replace(object + 512, object + 512, 0x30000000)});
    c.set(3, missing);
    suite.compare(*s, addRoster, {.reply = Services{}, .fault = true});
}
} // namespace roster

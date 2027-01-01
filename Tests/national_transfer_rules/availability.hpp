namespace selection {
using namespace owner;
constexpr Word match = fixture + 0x6000, comp = match + 128, stats = match + 256, index = match + 512,
               tournament = match + 768, player = match + 896, count = cells + 64, other = 0x1133005a;

struct Case {
    std::unique_ptr<State> s;
    Cpu c;
    Rewrite fn;
    Word found = stats, friendly{}, loan{}, first = 150, second = 160, rounds{};
    int close = 100, closingYear = 2001, limit = 81, limitYear = 2001;

    Case(Word pc, Rewrite target) : s(input(pc, random)), c(*s), fn(target) {
        c.set({{4, staff}, {5, match}});
        c.put32(object + 4, windows);
        c.put32(match + 20, comp);
        c.put16(match + 44, 2001);
        c.put16(match + 48, 152);
        c.put16(match + 52, 4);
        c.put32(toc - 0x7be4, count);
        c.put32(count, 2);
        c.put32(toc - 0x7b5c, count + 4);
        c.put32(count + 4, index);
        c.put32(toc - 0x7b54, count + 8);
        c.put32(count + 8, manager());
        c.put32(toc - 0x7a98, count + 12);
        c.put32(count + 12, today + 2);
        c.put16(today, 80);
        c.put16(today + 2, 2001);
        c.put32(staff, 1);
        c.put32(staff + 20, player);
        c.put32(staff + 36, clubs);
        c.put16(staff + 76, 78);
        c.put16(staff + 78, 2001);
        c.put16(staff + 92, 20);
        c.put8(staff + 109, 2);
        c.put32(clubs, 14);
        c.put32(stats + 8, 15);
        c.put8(stats + 28, 3);
        c.put32(comp, 1);
        for (unsigned i = 0; i < 12; ++i) c.put32(index + i * 4, tournament);
        c.put32(tournament + 8, stats + 64);
        c.put16(tournament + 64, 2001);
        Word key = cells + 100;
        for (const auto& [slot, id] : std::initializer_list<std::pair<Int, Word>>{
                 {-0x6918, 1}, {-0x691c, 2}, {-0x6928, 1}, {-0x692c, 2}, {-0x69e0, 1}, {-0x69e4, 2}, {-0x69e8, 3},
                 {-0x6a5c, 1}, {-0x6a64, 2}, {-0x6a60, 3}, {-0x7aa8, 4}, {-0x68c4, 5}, {-0x7a2c, 1},
                 {-0x7a4c, 2}, {-0x7a30, 3}, {-0x68c0, 4}}) {
            c.put32(toc + slot, key);
            c.put32(key, id);
            key += 4;
        }
    }
    static constexpr Word manager() { return fixture + 0x5400; }

    Word answer(State& state, Word target, unsigned) {
        Cpu in(state);
        switch (target) {
        case 0x105c47d0:
            require(in.r(3) == object && (in.r(4) == staff || in.r(4) == 0) && in.r(5) == match, "Common selection");
            return other;
        case 0x10459cb0:
            require(in.r(3) == stats + 64 && in.r(4) == player, "Club history");
            return found;
        case 0x10494d20:
            require(in.r(3) == manager() && in.r(4) == comp, "Friendly");
            return friendly;
        case 0x104648c0:
            return rounds++ ? second : first;
        case 0x10083110:
            require(in.r(3) == contracts, "Loan");
            return loan;
        case 0x107156f0:
        case 0x10717890: {
            bool shift = target == 0x10717890;
            if (shift) require(in.r(5) == 3, "Norwegian delay");
            in.put16(in.r(3), shift ? limit : close);
            in.put16(in.r(3) + 2, shift ? limitYear : closingYear);
            in.put8(in.r(3) + 4, 1);
            return in.r(3);
        }
        default: throw std::runtime_error(hex_address(target));
        }
    }
    // No scenario needs more than two round queries. Restart the script
    // for every execution, including non-returning dependency controls.
    Reply reply() {
        return [this](State& state, Word target, unsigned i) {
            if (i == 1) rounds = 0;
            return answer(state, target, i);
        };
    }
    void check(Word result) {
        auto out = suite.runCase(*s, fn, reply());
        require(Cpu(*out).r(3) == result, "Availability reason " + hex_address(s->pc));
    }
    void probes() {
        suite.compare(*s, fn, {.reply = reply(), .change = replace(match + 20, comp, 5)});
        c.set(5, missing);
        suite.compare(*s, fn, {.reply = reply(), .fault = true});
    }
};

void history(Word pc, Rewrite fn, bool three = false) {
    Case t(pc, fn);
    Cpu& c = t.c;
    const bool brazilian = fn == availability<brazil>;
    const Word denied = brazilian ? 4 : 1;
    t.check(denied);
    if (fn == availability<scotland>) {
        c.put16(match + 52, 5);
        t.check(other);
        c.put16(match + 52, 4);
    }
    c.put32(comp, 2);
    t.check(denied);
    if (three) {
        c.put32(comp, 3);
        t.check(denied);
    }
    c.put32(comp, 4);
    t.check(brazilian ? 0 : other);
    c.put32(match + 20, 0);
    t.check(brazilian ? 0 : other);
    c.put32(match + 20, comp);
    c.put32(comp, 1);
    c.put32(staff + 20, 0);
    t.check(brazilian ? 0 : other);
    c.put32(staff + 20, player);
    if (brazilian) {
        t.friendly = 0x101;
        t.check(0);
        t.friendly = 0x100;
    }
    t.found = 0;
    t.check(other);
    t.found = stats;
    c.put32(staff + 36, 0);
    t.check(other);
    c.put32(staff + 36, clubs);
    c.put32(stats + 8, 14);
    t.check(other);
    t.probes();
}

void continental() {
    Case t(0x105bf370, availability<europe>);
    Cpu& c = t.c;
    t.check(0);
    c.put8(staff + 109, 255);
    t.check(8);
    t.first = 151;
    t.check(other);
    c.put16(tournament + 64, 2002);
    t.check(other);
    c.put16(tournament + 64, 2001);
    c.put32(comp, 5);
    t.check(other);
    c.put32(comp, 6);
    t.check(other);
    c.put32(comp, 2);
    t.first = 230;
    t.check(0);
    t.first = 120;
    c.put32(comp, 3);
    t.check(0);
    c.put32(comp, 4);
    t.second = 161;
    t.check(8);
    c.put8(staff + 109, 2);
    t.check(0);
    c.put16(staff + 92, 19);
    t.check(other);
    c.put32(staff, 2);
    t.check(other);
    c.set(4, 0);
    suite.compare(*t.s, t.fn, {.reply = t.reply(), .fault = true});
    // Supply low memory solely to follow the original null arm through
    // the unconditional age read. The unmodified mapping faults above.
    t.s->memory.map(0, 128);
    t.check(other);
    c.set(4, staff);
    c.put32(staff, 0);
    c.put16(staff + 92, 20);
    t.probes();
}

void filtered(Word pc, Rewrite fn) {
    Case t(pc, fn);
    Cpu& c = t.c;
    c.put32(match + 20, 0);
    t.check(0);
    c.put32(match + 20, comp);
    c.put32(comp, 4);
    t.check(0);
    c.put32(comp, 1);
    t.friendly = 0x180;
    t.check(0);
    t.friendly = 0x100;
    if (fn == availability<norway>) {
        t.check(2);
        t.closingYear = 2000;
        t.check(5);
        t.closingYear = 2002;
        t.check(2);
        t.closingYear = 2001;
        t.close = 77;
        t.check(5);
        t.close = 78;
        t.limit = 80;
        t.check(other);
        t.limitYear = 2002;
        t.check(2);
        t.limitYear = 2000;
        t.check(other);
        t.limitYear = 2001;
        t.loan = contracts;
        t.check(other);
        c.put32(staff, 2);
        t.check(other);
        c.set(4, 0);
        suite.compare(*t.s, fn, {.reply = t.reply(), .fault = true});
        t.s->memory.map(0, 128);
        t.check(other);
        c.set(4, staff);
    } else t.check(other);
    t.probes();
}

void check() {
    for (Word pc : {0x106bcce0, 0x106bd010, 0x106bd7f0, 0x106be550, 0x105c3240, 0x106bec10, 0x106bef80}) {
        Case t(pc, baseSelection);
        t.check(other);
        const auto edit = [](State& s, Effects& effects, Word at, unsigned) {
            if (at == stack + 8) {
                effects.mutated = true;
                Cpu(s).set(4, 0);
            }
        };
        suite.compare(*t.s, baseSelection, {.reply = t.reply(), .on_write = edit});
        t.c.set(1, missing);
        suite.compare(*t.s, baseSelection, {.fault = true});
    }
    history(0x105bf250, availability<england>);
    history(0x106bda70, availability<ireland>, true);
    history(0x106be140, availability<northernIreland>, true);
    history(0x105c35a0, availability<scotland>);
    history(0x105be840, availability<brazil>);
    filtered(0x105c3a60, availability<spain>);
    filtered(0x105e0410, availability<usa>);
    filtered(0x105c2490, availability<norway>);
    continental();
}
} // namespace selection

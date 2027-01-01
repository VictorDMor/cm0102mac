struct Report {
    static constexpr Word contract = fixture + 0x10200;
    Word priority = 3, primary = contract;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x1077b770:
            require(c.u32(RandomPool::cursor) == RandomPool::base, "Training refill");
            return 0x87650006;
        case 0x10082f20:
            require(c.r(3) == receiver && c.r(4) == person, "Primary contract");
            return primary;
        case 0x1007c140:
            require(c.r(3) == receiver && c.r(4) == person && c.r(5) == primary, "Review priority");
            return priority;
        default: return News{}(s, target, n);
        }
    }
};
void trainingReportChecks() {
    using Pool = RandomPool;
    auto s = input(0x100eba60);
    Cpu c(*s);
    c.set({{4, manager}, {5, club}, {6, 1}});
    c.put32(manager + 28, profile);
    c.put32(toc - 0x7b7c, cells);
    for (int age : {20, 24, 25, 280}) {
        c.put16(person + 92, age);
        for (Word x : {0u, 1u, 2u, 0x80000001u, 0xffffffffu}) {
            Pool::reset(c, x);
            c.put16(Pool::base + 2, 0);
            auto out = suite.compare(*s, owner::trainingReport, {.reply = Report{}, .repeat_unobserved = true});
            Cpu o(*out);
            require(o.u32(fields) == 5005 && o.u32(item(8)) == Word(std::int32_t(x) % (std::int8_t(age) > 24 ? 2 : 3)) &&
                    o.u32(item(9)) == 999 && o.u32(fields + 192) == club, "Training praise age cutoff");
        }
        Pool::reset(c, 0, 0);
        suite.compare(*s, owner::trainingReport, {.reply = Report{}});
        if (age == 24 || age == 25) interrupted(*s, owner::trainingReport, 13, Report{});
    }
    c.set(6, 256);
    const auto concern = [&](Word priority, Word age, Word first, Word second, Word third, Word flags,
                             Word choice, Word draws, Word last = 10) {
        c.put16(person + 92, age);
        c.put8(person + 0x67, first);
        c.put8(person + 0x63, second);
        c.put8(person + 0x66, third);
        c.put32(Report::contract + 80, flags);
        Pool::reset(c, 0, last);
        for (Word i = 1; i <= 4; ++i) c.put16(Pool::base + 2 * i, 6);
        auto out = suite.compare(*s, owner::trainingReport, {.reply = Report{priority}, .repeat_unobserved = true});
        Cpu o(*out);
        require(o.u32(item(8)) == choice && !o.u32(item(9)) &&
                o.u32(Pool::cursor) == Pool::base + 2 * (draws % (1 + last / 2)), "Training concern and draw count");
    };
    concern(3, 20, 5, 5, 5, 1, 0, 1);
    concern(3, 20, 6, 5, 5, 1, 1, 2);
    concern(3, 20, 6, 6, 5, 1, 2, 3);
    concern(3, 20, 6, 6, 6, 1, 3, 3);
    concern(3, 21, 6, 6, 0, 0x20000, 3, 2);
    concern(3, 21, 6, 6, 0, 0x40000, 7, 3);
    concern(7, 21, 0, 0, 0, 1, 4, 0);
    concern(4, 21, 0, 0, 0, 0x100, 3, 0);
    concern(6, 21, 0, 0, 0, 2, 5, 0);
    concern(3, 20, 6, 6, 6, 0, 7, 4);
    for (Word salt : {0u, 1u, 0x7fffffffu, 0x80000000u, 0xfffffff9u}) {
        Pool::reset(c, salt, 12);
        for (Word i = 0; i <= 6; ++i) c.put16(Pool::base + 2 * i, i);
        suite.compare(*s, owner::trainingReport, {.reply = Report{255}});
    }
    Pool::reset(c, 1, 0);
    c.put16(Pool::base, 0);
    suite.compare(*s, owner::trainingReport, {.reply = Report{}});
    interrupted(*s, owner::trainingReport, 18, Report{});
    suite.compare(*s, owner::trainingReport, {.reply = Report{}, .change = replace(person + 20, manager + 28, 0)});
    suite.compare(*s, owner::trainingReport, {.reply = Report{4, 0}, .fault = true, .repeat_unobserved = true});
    // Map the low address only after checking the ordinary fault.
    // This distinguishes reading the flags from skipping that branch.
    s->memory.map(0, 84);
    c.put32(80, 1);
    auto absent = suite.compare(*s, owner::trainingReport, {.reply = Report{4, 0}});
    require(Cpu(*absent).u32(item(8)) == 3, "Absent primary still reads contract flags");
    for (Word at : {person + 20, manager + 28}) {
        c.put32(at, 0);
        suite.compare(*s, owner::trainingReport, {});
        c.put32(at, profile);
    }
    for (unsigned reg : {3, 4, 5}) {
        Word old = c.r(reg);
        c.set(reg, 0);
        suite.compare(*s, owner::trainingReport, {});
        c.set(reg, old);
    }
}
void trainingReportTextChecks() {
    auto s = input(0x100ebed0);
    Cpu c(*s);
    constexpr Word words[] = {1, 100, 101, 102, 2, 200, 201, 202};
    constexpr Word issues[] = {0x1334, 0x13f9, 0x149a, 0x1568, 0x1611, 0x16f0};
    constexpr Word positives[] = {0x1770, 0x182c, 0x18e1};
    for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
    for (Word full : {0, 1}) {
        c.set({{3, fields}, {4, full}, {5, document}});
        for (Word tag : {0, 999}) {
            c.put32(item(9), tag);
            for (int reason = -2; reason <= 8; ++reason) {
                c.put32(item(8), reason);
                for (Word links : {0, 3}) {
                    auto out = suite.compare(*s, owner::trainingReportText, {.reply = Complaints{1, 1, links}});
                    Cpu o(*out);
                    const Word pattern = tag ? positives[reason >= 0 && reason < 2 ? reason : 2] :
                                               issues[reason >= 0 && reason < 5 ? reason : 5];
                    require(o.u32(document) == (full ? pattern : ((reason + 1) & 1 ? 0x19ce : 0x1999)) &&
                            o.u32(linked) == (links ? 1 + full : 0), "Training report content and parity");
                }
                if (full && reason >= 0 && reason <= (tag ? 2 : 5))
                    suite.compare(*s, owner::trainingReportText, {.reply = News{}, .stop_at = 13});
                if (!tag && (reason == 0 || reason == 1)) interrupted(*s, owner::trainingReportText, full ? 18 : 15);
            }
        }
    }
    suite.compare(*s, owner::trainingReportText, {.reply = News{}, .change = replace(toc - 0x7be0, item(9), 0)});
    c.put32(toc - 0x7be0, missing);
    suite.compare(*s, owner::trainingReportText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

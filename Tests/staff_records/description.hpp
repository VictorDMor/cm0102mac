constexpr Word document = fixture + 0x14200, formatted = document + 0x40, links = document + 0x80,
               awardList = fixture + 0x14500, currency = fixture + 0x14900;
auto textInput(bool club, Word code) {
    auto s = eventInput(club ? 0x10388060 : 0x10386d80);
    Cpu c(*s);
    c.put32(toc - 0x7bb8, message);
    c.put32(toc - 0x7be0, active + 8);
    c.put32(active + 8, people);
    c.put32(toc - 0x7be8, active + 12);
    c.put32(active + 12, clubs);
    c.put32(toc - 0x7bbc, active + 16);
    c.put32(active + 16, league);
    c.put32(toc - 0x753c, active + 20);
    c.put32(active + 20, awardList);
    c.set({{4, entryData}, {5, document}});
    c.put32(entryData + 8, 1);
    c.put8(entryData + (club ? 8 : 12), code);
    Word field = entryData + (club ? 12 : 16);
    c.put32(field, 1);
    c.put32(field + 4, 2);
    c.put32(field + 8, 3);
    c.put32(field + 12, 4);
    c.put32(field + 16, 5);
    c.put8(league + 108 + 106, -9);
    c.put8(awardList + 104 + 100, -10);
    c.put8(team(1) + 571, -1);
    c.put8(team(1) + 578, -2);
    return s;
}

struct TextService {
    Word valid = 1;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x10727890:
            require(c.r(4) >= pool && c.r(4) < pool + 0xf00, "History template");
            c.put32(formatted, c.r(4) - pool);
            for (unsigned j = 5; j <= 10; ++j) c.put32(formatted + 4 * (j - 4), c.r(j));
            return c.r(3);
        case 0x1074b830:
            require(c.r(3) == document && c.r(4) == message, "Set linked text");
            c.put32(document, c.u32(formatted));
            return document;
        case 0x1074bab0: {
            auto k = c.u32(links);
            require(k < 4 && c.r(3) == document, "History link");
            c.put32(links + 12 * k + 4, c.r(4));
            c.put32(links + 12 * k + 8, c.r(5));
            c.put32(links + 12 * k + 12, c.r(6));
            c.put32(links, k + 1);
            return document;
        }
        case 0x100cb590: c.put32(c.r(6), c.r(9)); return c.r(6);
        case 0x100cbde0: return valid;
        case 0x1077b720:
            c.put32(currency, c.r(5));
            c.put32(currency + 4, c.r(6));
            c.put32(c.r(3), c.r(5));
            return 7;
        case 0x107189d0: c.put32(currency + 32, c.r(3)); return currency + 32;
        case 0x104769d0: c.put32(c.r(7), c.r(3)); return c.r(7);
        case 0x10476ec0: return 0xff;
        case 0x107467a0: return currency + 16;
        case 0x10009f20: c.put32(currency + 8, c.u32(c.r(3))); return 0x1234;
        case 0x1000b410:
            require(c.r(5) == 0x1234 && c.r(4) == 100 && c.r(7) == 5, "Fee formatting");
            c.put32(c.r(3), c.r(5));
            return c.r(3);
        case 0x100c6bf0: c.put8(c.r(6), -12); return currency + 24;
        default: return service(s, target, n);
        }
    }
};
void textChecks(bool club, Rewrite fn) {
    for (Word kind : {0, 1, 2, 5, 8, 9, 150, 255}) {
        auto s = textInput(club, kind);
        Cpu c(*s);
        auto run = [&](Word valid = 1) {
            return suite.compare(*s, fn, {.reply = TextService{valid}, .repeat_unobserved = true});
        };
        auto original = run();
        Cpu o(*original);
        if (kind == 255) {
            require(!o.u32(links) && !o.u32(document), "Unknown history kind");
            continue;
        }
        const Word data = entryData + (club ? 12 : 16);
        if (kind == 150) {
            require(o.u32(links + 8) == (club ? 2007 : 2005) && o.u32(links + 12) == (club ? coach(1) : team(1)),
                    "Reciprocal job links");
            if (club) require(!Cpu(*run(0x100)).u32(links), "Old name suppresses the link");
            for (Word status : {0, 1, 2, 0xffff}) {
                c.put32(data + (club ? 16 : 0), status);
                run();
            }
        } else {
            require(o.u32(links) == 1 && o.u32(links + 8) == 2000 && o.u32(links + 12) == league + 108 &&
                    o.i32(formatted + 4) == -9, "Competition link");
        }
        for (Word i = 1; i <= (kind == 150 && club ? 5u : 3u); ++i)
            suite.compare(*s, fn, {.reply = TextService{}, .stop_at = i});
        if (kind == 0) suite.compare(*s, fn, {.reply = TextService{}, .change = replace(data, data, 0)});
        if (kind == 8 || kind == 9) {
            c.put32(data, Word(-1));
            suite.compare(*s, fn, {.reply = TextService{}, .fault = true, .repeat_unobserved = true});
            s->memory.map(0, 0x1000);
            require(!Cpu(*run()).u32(links), "No competition to link with low page mapped");
        }
    }
}
void clubTextChecks() { textChecks(true, owner::describeClub); }

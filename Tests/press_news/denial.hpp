struct Denial {
    Word count = 1, personal = 0;
    bool detach = false;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        if (target == 0x103fc710) {
            require(c.r(3) == receiver && c.r(4) == person && c.r(5) == 216 && c.r(7) == 30, "Transfer readership");
            for (int i = 0; i < std::int8_t(count); ++i) c.put32(c.r(6) + 4 * i, club + 584 * i);
            return count;
        }
        if (target == 0x100d9520) {
            require(c.r(3) == person, "Preferred chairman");
            if (detach) c.put32(person + 20, 0);
            return personal;
        }
        if (target == 0x1077b770) return 7;
        if (target == 0x102cc140) c.put32(fields + 204, c.u32(fields + 204) + 1);
        return News{}(s, target, n);
    }
};

void denialChecks() {
    using Pool = RandomPool;
    auto s = input(0x100e9d10);
    Cpu c(*s);
    c.set({{5, manager}, {6, 0}});
    c.put32(manager + 28, profile + 256);
    c.put32(toc - 0x7b40, cells);
    c.put8(profile + 256 + 54, 12);
    Pool::reset(c, 0);
    c.put16(Pool::base + 4, 10);
    c.put16(Pool::base + 6, 9);
    for (int reputation : {8000, 8001}) {
        c.put16(profile + 12, reputation);
        for (Word count : {0, 1, 2, 30, 255}) {
            auto story = suite.compare(*s, owner::denial, {.reply = Denial{count}, .repeat_unobserved = true});
            Cpu o(*story);
            const bool global = reputation == 8001;
            const Word sent = global || count == 255 ? 0 : count;
            require(o.u32(fields) == 4030 && o.u32(item(4)) == Word(-1) && o.u32(item(5)) == 1 &&
                    o.u32(item(7)) == 2 && o.u32(item(10)) == 202 && o.u32(fields + 204) == sent &&
                    o.u32(fields + 188) == (global ? 0x102cc8e0 : sent ? 0x102cc140 : 0),
                    "World reputation changes the recipients");
            if (sent) require(o.u32(fields + 192) == club + 584 * (sent - 1), "Last subscribed club");
        }
    }
    c.set(6, club);
    c.put16(Pool::base + 6, 10);
    auto tied = suite.compare(*s, owner::denial, {.reply = Denial{}});
    require(Cpu(*tied).u32(item(7)) == Word(-1), "A tie does not quote the chairman");
    suite.compare(*s, owner::denial, {.reply = Denial{2, 1, true}});
    c.put32(toc - 0x7b40, cells + 40);
    suite.compare(*s, owner::denial, {.reply = Denial{}});
    c.put32(toc - 0x7b40, cells);
    for (int value : {-128, -1, 0, 1, 127}) {
        c.put8(profile + 256 + 54, value);
        for (Word salt : {0u, 0x80000000u, ~0u}) {
            Pool::reset(c, salt);
            c.put16(Pool::base + 4, 0);
            suite.compare(*s, owner::denial, {.reply = Denial{}});
        }
    }
    Pool::reset(c, 0, 0);
    c.put16(Pool::base, 0);
    suite.compare(*s, owner::denial, {.reply = Denial{}});
    interrupted(*s, owner::denial, 15, Denial{});
    c.put16(profile + 12, 8000);
    c.set(6, 0);
    interrupted(*s, owner::denial, 16, Denial{2, 1});
    c.put32(manager + 28, 0);
    suite.compare(*s, owner::denial, {.reply = Denial{}});
    suite.compare(*s, owner::denial, {.reply = Denial{}, .change = replace(person + 20, person + 20, 0)});
    c.put32(person + 20, 0);
    suite.compare(*s, owner::denial, {});
    c.put32(person + 20, profile);
    for (unsigned reg : {3, 4, 5}) {
        Word old = c.r(reg);
        c.set(reg, 0);
        suite.compare(*s, owner::denial, {.reply = Denial{}});
        c.set(reg, old);
    }
    c.put32(manager + 28, missing);
    suite.compare(*s, owner::denial, {.reply = Denial{}, .fault = true, .repeat_unobserved = true});
}

void denialTextChecks() {
    auto s = input(0x100ea160);
    Cpu c(*s);
    constexpr Word words[] = {1, 100, 101, 102, 0, 1, 0, 2, 200, 201, 202};
    for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
    for (Word full : {0, 1}) {
        c.set({{3, fields}, {4, full}, {5, document}});
        for (int quote : {-1, 0, 2, 3}) for (int manner : {-1, 0, 1, 2}) for (Word site : {Word(0), stadium}) {
            c.put32(club + 60, site);
            c.put32(item(6), manner);
            c.put32(item(7), quote);
            for (Word valid : {0, 1}) {
                auto text = suite.compare(*s, owner::denialText, {.reply = News{valid}});
                Cpu o(*text);
                const Word first = quote < 0 ? 0x3e6 : (quote & 1) ? 0x226 : 0x2e2;
                const Word second = quote < 0 ? 0x530 : 0x473;
                const Word third = quote < 0 ? 0x841 : site ? 0x5be : 0x70d;
                require(o.u32(document) == (full ? (manner == 0 ? first : manner == 1 ? second : third) : 0x8c3) &&
                        o.u32(linked) == 1 + valid * (2 + (quote >= 0)), "Chairman quote, stadium and links");
            }
            suite.compare(*s, owner::denialText, {.reply = News{}, .stop_at = unsigned(quote < 0 ? 14 : 15)});
        }
        interrupted(*s, owner::denialText, 22);
    }
    suite.compare(*s, owner::denialText, {.reply = News{}, .change = replace(toc - 0x7be0, item(7), Word(-1))});
    c.put32(club + 60, missing);
    suite.compare(*s, owner::denialText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

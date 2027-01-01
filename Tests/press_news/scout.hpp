struct ScoutScreen {
    Word open = 1, injury = 0, position = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x1077b770: return RandomPool::refill(s, target, 1);
        case 0x100d9440:
            require(c.r(3) == clubs && c.r(4) == names, "Scouting club calendar");
            return open;
        case 0x1018c340:
            require(c.r(3) == stadium && c.r(4) == person, "Watched player injury");
            return injury;
        case 0x103b05c0:
            require(c.r(3) == prizes && c.r(4) == clubs && c.r(5) == person && !c.r(6), "Interested club squad");
            return position;
        default: return News{}(s, target, n);
        }
    }
};

void scoutChecks() {
    using Pool = RandomPool;
    auto s = input(0x100e92d0);
    Cpu c(*s);
    c.set(4, clubs);
    c.put32(toc - 0x7b80, names);
    c.put32(toc - 0x7ba0, cells + 16);
    c.put32(toc - 0x7a6c, cells + 20);
    c.put32(cells + 16, stadium);
    c.put32(cells + 20, prizes);
    for (Word value : {0u, 1u, 2u, 0x80000000u, ~0u}) {
        Pool::reset(c, value, 2);
        c.put16(Pool::base + 2, 0);
        for (ScoutScreen test : {ScoutScreen{}, {0}, {256}, {1, 1}, {1, 256}, {1, 0, 19}, {1, 0, 255}, {1, 0, 128}}) {
            auto sent = suite.compare(*s, owner::scout, {.reply = test, .repeat_unobserved = true});
            Cpu o(*sent);
            const bool ok = (test.open & 255) && !test.injury && std::int8_t(test.position) >= 0;
            require(o.u32(fields) == 4029 && o.u32(item(4)) == 0 && o.u32(item(5)) == 1 &&
                    o.u32(item(6)) == Word(std::int32_t(value) % 3) && o.u32(fields + 192) == (ok ? club : 0) &&
                    o.u32(Pool::cursor) == Pool::base + 2, "Wording draw precedes all three publication filters");
        }
    }
    Pool::reset(c, 0, 0);
    suite.compare(*s, owner::scout, {.reply = ScoutScreen{}});
    interrupted(*s, owner::scout, 13, ScoutScreen{});
    c.put32(cells + 16, 0);
    suite.compare(*s, owner::scout, {.reply = ScoutScreen{}});
    suite.compare(*s, owner::scout, {.reply = ScoutScreen{}, .change = replace(person + 20, person + 36, 0)});
    for (Word at : {person + 20, person + 36}) {
        Word old = c.u32(at);
        c.put32(at, 0);
        suite.compare(*s, owner::scout, {});
        c.put32(at, old);
    }
    for (unsigned reg : {3, 4}) {
        auto old = c.r(reg);
        c.set(reg, 0);
        suite.compare(*s, owner::scout, {});
        c.set(reg, old);
    }
    c.put32(toc - 0x7a6c, missing);
    suite.compare(*s, owner::scout, {.reply = ScoutScreen{}, .fault = true, .repeat_unobserved = true});
}

void scoutTextChecks() {
    auto s = input(0x100e9a20);
    Cpu c(*s);
    constexpr Word words[] = {1, 100, 101, 102, 0, 1};
    for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
    for (Word length : {256, 1}) {
        c.set({{3, fields}, {4, length}, {5, document}});
        const bool full = length & 255;
        for (int choice : {-1, 0, 1, 2}) {
            c.put32(item(6), choice);
            for (Word valid : {0, 1}) {
                auto text = suite.compare(*s, owner::scoutText, {.reply = News{valid}, .repeat_unobserved = true});
                Cpu o(*text);
                require(o.u32(document) == (full ? (choice == 0 ? 0 : choice == 1 ? 0x97 : 0x149) : 0x1f7) &&
                        o.u32(linked) == full + valid, "Scout text and links");
                if (valid) require(o.u32(linked + 8) == (full ? 2007 : 2010), "Full and short scout link types");
            }
            if (!choice) interrupted(*s, owner::scoutText, full ? 13 : 12);
            if (full && choice > 0) suite.compare(*s, owner::scoutText, {.reply = News{}, .stop_at = 9});
        }
    }
    suite.compare(*s, owner::scoutText, {.reply = News{}, .change = replace(toc - 0x7be0, item(0), 2)});
    c.put32(toc - 0x7be8, missing);
    suite.compare(*s, owner::scoutText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

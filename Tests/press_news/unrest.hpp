struct Unrest {
    Word favourite = 1, enabled = 1;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        if (target == 0x100da0b0) {
            require(c.r(3) == person && c.r(4) == club, "Preferred club");
            return favourite;
        }
        if (target == 0x1077b770) return n == 12 ? 0u : 1u;
        return Complaints{enabled}(s, target, n);
    }
};
void unrestChecks() {
    using Pool = RandomPool;
    auto s = input(0x100ea600);
    Cpu c(*s);
    c.set(4, manager);
    c.put32(manager + 20, profile + 256);
    const auto story = [&](int type, int first, int second, int effort, int cooperation,
                           Word expected, Word draws, Word pool = 1, Word favourite = 1) {
        c.set(5, type);
        c.put8(person + 103, first);
        c.put8(manager + 103, second);
        c.put8(profile + 256 + 68, effort);
        c.put8(profile + 256 + 63, cooperation);
        Pool::reset(c, 0);
        for (unsigned i = 1; i <= 3; ++i) c.put16(Pool::base + 2 * i, pool);
        auto result = suite.compare(*s, owner::unrest, {.reply = Unrest{favourite}, .repeat_unobserved = true});
        Cpu o(*result);
        require(o.u32(fields) == 3015 && o.u32(item(8)) == Word(std::int8_t(type)) && o.u32(item(9)) == expected &&
                o.u32(Pool::cursor) == Pool::base + 2 * draws, "Dispute and number of draws");
    };
    story(0, 1, 0, 0, 0, 0, 1);
    story(0, 1, 0, 0, 0, 0, 2, 0);
    story(0, 4, 0, 0, 0, 1, 2);
    story(0, 4, 0, 0, 0, 3, 1, 0, 0);
    story(0, 5, 0, 0, 0, 3, 0);
    story(0, 15, 0, 0, 0, 3, 0);
    story(0, 16, 0, 0, 0, 2, 1);
    story(0, 16, 0, 0, 0, 3, 1, 0);
    story(1, 16, 0, 0, 0, 1, 1);
    story(2, 16, 4, 5, 5, 0, 0);
    story(2, 16, 5, 4, 5, 1, 0);
    story(2, 16, 5, 5, 4, 2, 0);
    story(2, 16, 5, 5, 5, 4, 1);
    story(2, 15, 0, 0, 0, 5, 1, 2);
    c.put32(manager + 20, 0);
    story(2, 16, 5, 0, 0, 3, 1, 0);
    for (auto [type, trait, count] : {std::array{0, 1, 17}, {0, 16, 14}, {1, 1, 14}, {2, 16, 14}, {2, 15, 14}}) {
        c.set(5, type);
        c.put8(person + 103, trait);
        Pool::reset(c, 0, 0);
        c.put16(Pool::base, 0);
        suite.compare(*s, owner::unrest, {.reply = Unrest{}});
        interrupted(*s, owner::unrest, count, Unrest{});
    }
    c.set(5, 1);
    for (Word salt : {0x80000000u, 0xfffffffeu}) {
        Pool::reset(c, salt);
        c.put16(Pool::base + 2, 0);
        suite.compare(*s, owner::unrest, {.reply = Unrest{}});
    }
    suite.compare(*s, owner::unrest, {.reply = Unrest{0, 0}});
    suite.compare(*s, owner::unrest, {.reply = Unrest{}, .change = replace(person + 20, person + 36, 0)});
    c.put32(person + 36, 0);
    suite.compare(*s, owner::unrest, {.reply = Unrest{}});
    c.put32(person + 36, club);
    c.put32(person + 20, 0);
    suite.compare(*s, owner::unrest, {});
    c.put32(person + 20, profile);
    for (unsigned reg : {3, 4}) {
        Word old = c.r(reg);
        c.set(reg, 0);
        suite.compare(*s, owner::unrest, {});
        c.set(reg, old);
    }
    c.put32(manager + 44, missing);
    suite.compare(*s, owner::unrest, {.reply = Unrest{}, .fault = true, .repeat_unobserved = true});
}
void unrestTextChecks() {
    auto s = input(0x100eaa90);
    Cpu c(*s);
    constexpr Word words[] = {1, 100, 101, 102, 2, 200, 201, 202};
    constexpr Word discussion[] = {0x921, 0x9ae, 0xa33, 0xaaf};
    constexpr Word opinions[] = {0xb87, 0xc12, 0xca8, 0xd1d, 0xd9f, 0xe45};
    for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
    for (Word full : {0, 1}) {
        c.set({{3, fields}, {4, full}, {5, document}});
        for (int type : {-1, 0, 1, 2}) {
            c.put32(item(8), type);
            for (Word reason = 0; reason <= 5; ++reason) {
                c.put32(item(9), reason);
                for (Word valid : {0, 1}) {
                    auto out = suite.compare(*s, owner::unrestText, {.reply = News{valid}});
                    Cpu o(*out);
                    const Word text = type == 0 ? discussion[std::min(3u, reason)] : type == 1 ? 0xb14 : opinions[reason];
                    const Word heading = type == 0 ? (reason < 2 ? 0xec9 : 0xf09) :
                                         type == 1 ? 0xf41 : (reason >= 1 && reason <= 3 ? 0xf79 : 0xfad);
                    require(o.u32(document) == (full ? text : heading) && o.u32(linked) == valid * (1 + full),
                            "Anonymous unrest headline still attempts a player link");
                }
                suite.compare(*s, owner::unrestText, {.reply = News{}, .stop_at = unsigned(full ? 13 : 8)});
            }
        }
        interrupted(*s, owner::unrestText, full ? 18 : 11);
    }
    suite.compare(*s, owner::unrestText, {.reply = News{}, .change = replace(toc - 0x7be0, item(0), 2)});
    c.put32(toc - 0x7be0, missing);
    suite.compare(*s, owner::unrestText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

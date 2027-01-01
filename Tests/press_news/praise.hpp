void praiseChecks() {
    using Pool = RandomPool;
    for (Word root : {0x100ec300, 0x100ec760, 0x100eccb0}) {
        const bool chance = root == 0x100eccb0, turned = root == 0x100ec760;
        auto fn = chance ? owner::firstTeam : turned ? owner::turnaround : owner::goodForm;
        auto s = input(root);
        Cpu c(*s);
        auto other = clubs + 2 * 584;
        c.put32(other, 2);
        c.set({{5, other}, {6, 19}});
        for (int current : {7250, 7251}) {
            c.put16(profile + 10, current);
            for (int rating : {6250, 6251}) {
                c.put16(club + 492, rating);
                for (Word salt : {0u, 1u, 0x80000001u, 0xffffffffu}) {
                    Pool::reset(c, salt, 2);
                    c.put16(Pool::base + 2, 0);
                    auto sent = suite.compare(*s, fn, {.reply = News{}, .repeat_unobserved = true});
                    Cpu o(*sent);
                    require(o.u32(fields) == (chance ? 3042 : turned ? 3041 : 3038) &&
                            o.u32(fields + 192) == club && o.u32(item(0)) == 1 && o.u32(item(4)) == 1 &&
                            o.u32(item(5)) == (current > 7250 ? 2 : 1) && o.u32(item(6)) == 2 &&
                            o.u32(item(9)) == 202, "Player, team, paper and manager");
                    const bool draw = chance && rating > 6250;
                    require(o.u32(Pool::cursor) == Pool::base + 2 * draw, "Club reputation gates the draw");
                    if (chance)
                        require(o.u32(item(10)) == (draw ? Word(std::int32_t(salt) % 2) : 0), "First-team quote");
                    if (turned) require(o.u32(item(10)) == 2 && o.u32(item(11)) == 19, "Other club and count");
                }
            }
        }
        auto respond = [](State& state, Word target, unsigned n) {
            if (target == 0x1077b770) return Pool::refill(state, target, 1);
            return News{}(state, target, n);
        };
        Pool::reset(c, 0, 0);
        suite.compare(*s, fn, {.reply = respond});
        interrupted(*s, fn, chance || turned ? 14 : 12, respond);
        suite.compare(*s, fn, {.reply = respond, .change = replace(club + 44, club, 2)});
        for (Word at : {person + 20, person + 12, club + 44, club + 60, stadium + 16, club + 144}) {
            auto saved = c.u32(at);
            c.put32(at, 0);
            require(!Cpu(*suite.compare(*s, fn, {})).u32(fields), "Incomplete praise");
            c.put32(at, saved);
        }
        for (unsigned reg = 3; reg <= (turned ? 5u : 4u); ++reg) {
            auto saved = c.r(reg);
            c.set(reg, 0);
            suite.compare(*s, fn, {});
            c.set(reg, saved);
        }
        c.put32(manager + 44, missing);
        suite.compare(*s, fn, {.reply = respond, .fault = true, .repeat_unobserved = true});
    }
}

void praiseTextChecks() {
    for (Word root : {0x100ec4b0, 0x100ec950, 0x100ecee0}) {
        const bool chance = root == 0x100ecee0, turned = root == 0x100ec950;
        auto fn = chance ? owner::firstTeamText : turned ? owner::turnaroundText : owner::goodFormText;
        auto s = input(root);
        Cpu c(*s);
        constexpr Word words[] = {1, 100, 101, 102, 1, 1, 2, 200, 201, 202, 2, 19};
        for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
        for (Word full : {256, 1}) {
            const bool body = full & 255;
            c.set({{3, fields}, {4, full}, {5, document}});
            for (Word paper : {1, 2}) {
                c.put32(item(5), paper);
                for (Word value : {0, 1, 256}) {
                    if (chance) c.put32(item(10), value);
                    for (Word active : {0, 1}) {
                        auto text = suite.compare(*s, fn, {.reply = News{active}, .repeat_unobserved = true});
                        Cpu o(*text);
                        const Word pattern = chance ? (body ? (value ? 0x1ded : 0x1f20) : 0x204a) :
                                             turned ? (body ? 0x1bd6 : 0x1d44) : (body ? 0x1a49 : 0x1b3a);
                        require(o.u32(document) == pattern && o.u32(linked) == active + (body ? (turned ? 3 : chance ? 2 : 0) : 0),
                                "Player quote and links");
                        if (body && turned)
                            require(o.u32(linked + 12 * (3 + active)) == clubs + 2 * 584 &&
                                    o.u32(stack - 0x17d0 + 0x84) == 19, "Match count and other club");
                        if (body && chance)
                            require(o.u32(stack - 0x1760 + 0x40) == (paper == 1 ? 0x1d81 : 0x1db4), "Independent paper choice");
                    }
                }
            }
            interrupted(*s, fn, body ? (chance ? 20 : turned ? 23 : 17) : 9);
        }
        c.put32(item(5), 1);
        c.put32(item(10), 0);
        suite.compare(*s, fn, {.reply = News{}, .stop_at = unsigned(chance ? 14 : turned ? 16 : 13)});
        if (chance) suite.compare(*s, fn, {.reply = News{}, .stop_at = 15});
        suite.compare(*s, fn, {.reply = News{}, .change = replace(toc - 0x7be0, item(0), 2)});
        c.put32(toc - 0x7be0, missing);
        suite.compare(*s, fn, {.reply = News{}, .fault = true, .repeat_unobserved = true});
    }
}

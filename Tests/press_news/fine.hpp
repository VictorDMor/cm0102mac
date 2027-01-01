void fineChecks() {
    auto s = input(0x100ed700);
    Cpu c(*s);
    c.set({{3, club}, {5, 15000}});
    c.put32(nation + 104, 4);
    for (int rating : {4750, 4751}) {
        c.put16(club + 492, rating);
        for (Word reason : {0, 1, 255, 256}) {
            c.set(4, reason);
            auto sent = suite.compare(*s, owner::fine, {.reply = News{}, .repeat_unobserved = true});
            Cpu o(*sent);
            const bool national = (reason & 255) && rating > 4750;
            require(o.u32(fields) == 6028 && o.u32(item(0)) == 1 && o.u32(item(1)) == 2 &&
                        o.u32(item(5)) == 4 && o.u32(item(6)) == Word(std::int8_t(reason)) &&
                        o.u32(item(7)) == 15000 && o.u32(fields + 192) == (national ? nation : club),
                    "Nation and club fine");
        }
    }
    auto vacant = [](State& state, Word target, unsigned n) {
        if (n == 2) Cpu(state).put32(club + 144, 0);
        return News{}(state, target, n);
    };
    auto alert = suite.compare(*s, owner::fine, {.reply = vacant});
    for (Word i = 1; i <= 4; ++i) require(Cpu(*alert).u32(item(i)) == Word(-1), "Vacant after distribution started");
    interrupted(*s, owner::fine, 10, vacant);
    c.set(4, 1);
    interrupted(*s, owner::fine, 10);
    suite.compare(*s, owner::fine, {.reply = News{}, .change = replace(club + 44, club + 144, 0)});
    for (Word at : {club + 44, club + 144}) {
        auto saved = c.u32(at);
        c.put32(at, 0);
        suite.compare(*s, owner::fine, {});
        c.put32(at, saved);
    }
    c.set(3, 0);
    suite.compare(*s, owner::fine, {});
    c.set(3, club);
    c.put32(club + 44, missing);
    suite.compare(*s, owner::fine, {.reply = News{}, .fault = true, .repeat_unobserved = true});

    s = input(0x100ed880);
    Cpu r(*s);
    r.put32(toc - 0x7b98, cells + 16);
    r.put32(cells + 16, nation - 4 * 296);
    r.put8(nation + 277, -3);
    constexpr Word words[] = {1, 2, 200, 201, 202, 4, 1, 15000};
    for (Word i = 0; i < std::size(words); ++i) r.put32(item(i), words[i]);
    for (Word full : {0, 1}) {
        r.set({{3, fields}, {4, full}, {5, document}});
        for (Word reason : {0, 1, 256}) {
            r.put32(item(6), reason);
            auto text = suite.compare(*s, owner::fineText, {.reply = News{}, .repeat_unobserved = true});
            Cpu o(*text);
            require(o.u32(document) == (full ? (reason ? 0x233a : 0x220a) : 0x246e) &&
                    o.u32(stack - 0x1980 + 0x4c) == 15000 && o.u32(linked) == full + 1,
                    "Amount converted even in short fine heading");
            if (reason < 2) interrupted(*s, owner::fineText, full ? 16 : 14);
        }
    }
    suite.compare(*s, owner::fineText, {.reply = News{}, .change = replace(toc - 0x55fc, item(7), 5000)});
    r.put32(toc - 0x7b98, missing);
    suite.compare(*s, owner::fineText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

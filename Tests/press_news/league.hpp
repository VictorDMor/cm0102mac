void rulesChecks() {
    auto s = input(0x100edaf0);
    Cpu c(*s);
    for (Word code : {0, 1, 127, 128, 255, 256, 257}) {
        c.set(3, code);
        auto sent = suite.compare(*s, owner::transferRules, {.reply = News{}, .repeat_unobserved = true});
        Cpu o(*sent);
        require(o.u32(fields) == 4033 && o.u32(item(0)) == Word(std::int8_t(code)) &&
                o.u32(fields + 188) == 0x102cc8e0, "Transfer announcement goes to the general list");
    }
    interrupted(*s, owner::transferRules, 3);
    suite.compare(*s, owner::transferRules, {.reply = News{}, .change = replace(cells, fields + 200, 1)});
    c.put32(toc - 0x7bf0, missing);
    suite.compare(*s, owner::transferRules, {.reply = News{}, .fault = true, .repeat_unobserved = true});

    s = input(0x100edb50);
    Cpu r(*s);
    for (Word length : {0, 1, 0xff, 256}) {
        r.set({{3, fields}, {4, length}, {5, document}});
        for (Word code : {0, 1, -1, 256}) {
            r.put32(item(0), code);
            auto text = suite.compare(*s, owner::transferRulesText, {.reply = News{}, .repeat_unobserved = true});
            require(Cpu(*text).u32(document) ==
                    (length & 255 ? (code ? 0x24d0 : 0x25e7) : (code ? 0x273f : 0x2764)),
                    "Announcement and contract renewal rumours");
            if (length < 2 && code < 2) interrupted(*s, owner::transferRulesText, 3);
        }
    }
    suite.compare(*s, owner::transferRulesText, {.reply = News{}, .change = replace(toc - 0x55fc, item(0), 0)});
    r.set(2, missing);
    suite.compare(*s, owner::transferRulesText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

void insuranceChecks() {
    auto s = input(0x100edc10);
    Cpu c(*s);
    c.set({{3, club}, {4, person}});
    for (Word amount : {0, -1000, 900000}) {
        c.set(5, amount);
        auto sent = suite.compare(*s, owner::insurance, {.reply = News{}, .repeat_unobserved = true});
        Cpu out(*sent);
        require(out.u32(fields) == 4034 && out.u32(fields + 192) == club && out.u32(item(4)) == amount &&
                out.u32(item(5)) == 1 && out.u32(item(2)) == 101, "Insured player, amount and club");
    }
    interrupted(*s, owner::insurance, 8);
    suite.compare(*s, owner::insurance, {.reply = News{}, .change = replace(person, club, 2)});
    c.put32(person + 48, missing);
    suite.compare(*s, owner::insurance, {.reply = News{}, .fault = true, .repeat_unobserved = true});

    s = input(0x100edce0);
    Cpu r(*s);
    r.set({{3, fields}, {5, document}});
    constexpr Word words[] = {1, 100, 101, 102, 900000, 1};
    for (Word i = 0; i < std::size(words); ++i) r.put32(item(i), words[i]);
    for (Word length : {0x100, 1}) {
        r.set(4, length);
        const bool full = length == 1;
        for (int id : {-2, -1, 0, 1}) {
            r.put32(item(5), id);
            for (Word active : {0, 1, 0x100, 0x80}) {
                const bool linkStaff = active & 255, linkClub = full && id >= 0;
                auto text = suite.compare(*s, owner::insuranceText, {.reply = News{active}, .repeat_unobserved = true});
                Cpu o(*text);
                require(o.u32(document) == (full ? 0x2787 : 0x285c) && o.u32(linked) == Word(linkStaff + linkClub),
                        "Retirement notice");
                if (linkStaff) require(o.u32(linked + 8) == 2007 && o.u32(linked + 12) == person, "Retired staff target");
                if (linkClub) require(o.u32(linked + 4 + 12 * linkStaff) == clubs + 584 * id + 494,
                                     "Link the long name after describing the short one");
            }
        }
        interrupted(*s, owner::insuranceText, full ? 14 : 11);
    }
    suite.compare(*s, owner::insuranceText, {.reply = News{}, .change = replace(cells + 8, cells + 8, clubs + 4)});
    r.put32(item(5), 0x10000);
    suite.compare(*s, owner::insuranceText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

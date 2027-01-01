void awardChecks() {
    auto s = input(0x100ed220);
    Cpu c(*s);
    for (int rep : {-32768, -1, 0, 7249, 7250, 7251, 10000, 32767}) {
        for (Word world : {0, 10000}) {
            c.put16(profile + 10, rep);
            c.put16(profile + 12, world);
            auto result = suite.compare(*s, owner::award, {.reply = News{}, .repeat_unobserved = true});
            Cpu o(*result);
            require(o.u32(fields) == 3043 && o.u32(fields + 192) == club, "Player thanks manager");
            const Word words[] = {1, 100, 101, 102, 1, rep > 7250 ? 2u : 1u, 2, 200, 201, 202, 1};
            for (Word i = 0; i < std::size(words); ++i)
                require(o.u32(item(i)) == words[i], "Current reputation selects the paper");
        }
    }
    interrupted(*s, owner::award, 13);
    suite.compare(*s, owner::award, {.reply = News{}, .change = replace(person + 12, person + 12, 0)});
    for (Word field : {person + 20, person + 12, club + 44, club + 60, stadium + 16, club + 144}) {
        auto old = c.u32(field);
        c.put32(field, 0);
        require(!Cpu(*suite.compare(*s, owner::award, {})).u32(fields), "Incomplete award data");
        c.put32(field, old);
    }
    for (unsigned reg : {3, 4, 5}) {
        auto old = c.r(reg);
        c.set(reg, 0);
        suite.compare(*s, owner::award, {});
        c.set(reg, old);
    }
    c.put32(manager + 44, missing);
    suite.compare(*s, owner::award, {.reply = News{}, .fault = true, .repeat_unobserved = true});
}

void awardTextChecks() {
    auto s = input(0x100ed3f0);
    Cpu c(*s);
    c.set({{3, fields}, {5, document}});
    Word words[] = {1, 100, 101, 102, 1, 1, 2, 200, 201, 202, 1};
    for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
    c.put32(club + 144, staff + 336);
    c.put32(person + 36, clubs + 2 * 584);
    for (Word paper : {0, 1, 2}) {
        c.put32(item(5), paper);
        for (Word full : {0x100, 1, 0xff}) {
            c.set(4, full);
            for (Word valid : {0, 1, 256, 255}) {
                const bool body = (full & 255) != 0, current = (valid & 255) != 0;
                auto out = suite.compare(*s, owner::awardText, {.reply = News{valid}, .repeat_unobserved = true});
                Cpu o(*out);
                require(o.u32(document) == (body ? 0x2086 : 0x21c1) && o.u32(linked) == Word(body + current),
                        "Player thanks the original manager");
                if (current) require(o.u32(linked + 8) == 2010 && o.u32(linked + 12) == person, "Player link");
                if (body) {
                    auto frame = stack - 0x1770;
                    require(o.u32(frame + 0x84) == 2 && o.u32(frame + 0x214) == 1 &&
                            o.u32(frame + 0x50) == (paper == 1 ? 0x1d81 : 0x1db4) &&
                            o.u32(linked + 12 * (1 + current)) == club, "Original club and names survive a move");
                }
            }
        }
    }
    interrupted(*s, owner::awardText, 19);
    c.put32(item(5), 1);
    suite.compare(*s, owner::awardText, {.reply = News{}, .stop_at = 14});
    suite.compare(*s, owner::awardText, {.reply = News{}, .change = replace(toc - 0x7be8, cells + 8, clubs + 4)});
    c.put32(item(10), 0x100000);
    suite.compare(*s, owner::awardText, {.reply = News{}, .fault = true, .repeat_unobserved = true});
    c.set(4, 0);
    interrupted(*s, owner::awardText, 9);
}

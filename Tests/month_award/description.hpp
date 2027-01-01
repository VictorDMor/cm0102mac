constexpr Word box = fixture + 0x7100, output = fixture + 0x7200, monthText = fixture + 0x7400;
constexpr Word frame = stack - 0x300, shortName = frame + 0x120, fullName = frame + 0x1e8, roleText = frame + 0x58;

struct Article {
    Word id, variant, team;
    bool detailed, staff, special, overrideRole, link;

    auto state() const {
        auto s = contest(0x10443290);
        Cpu c(*s);
        c.put32(toc - 0x7bb8, output);
        c.put8(prize + 0x63, 0xff);
        c.put8(prize + 0x64, 0x7f);
        c.put8(club + 0x23b, 0xfe);
        c.set({{4, news}, {5, box}, {6, detailed ? 0x80000001u : 0x100u}});
        const Word fields[]{71, 72, id, 100, 101, 102, team, 0x10b, 2001,
                            special ? 0x420eau : 0x420e9u, variant, Word(staff), 0x100fff4, 0x401,
                            Word(overrideRole)};
        for (Word i = 0; i < std::size(fields); ++i) c.put32(news + 4 * i, fields[i]);
        return s;
    }
    Word pattern() const {
        if (detailed) {
            if (team == Word(-1)) return 0x416;
            if (staff || special || !variant) return 0x15b;
            return variant == 1 ? 0x232 : 0x324;
        }
        constexpr Word forms[]{0x4cb, 0x4f6, 0x552, 0x57b, 0x5a7, 0x5f5};
        if (std::int32_t(id) < 0) return forms[5];
        return forms[(id / (variant + 1)) % 6];
    }
    Word reply(State& state, Word target, unsigned i) const {
        Cpu c(state);
        switch (target) {
        case 0x102cb570: {
            constexpr Word fields[]{2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14};
            require(c.r(3) == news && c.r(4) == fields[i - 1], "Read published fields in order");
            return c.u32(news + 4 * c.r(4));
        }
        case 0x100d6300:
            require(!staff && !special && c.r(3) == Word(-12) && c.r(4) == roleText &&
                        c.r(5) == 200 && c.r(6) == 1, "Position label");
            return 12;
        case 0x100cb590:
            require(c.r(3) == 100 && c.r(4) == 101 && c.r(5) == 102 && c.r(7) == 200 &&
                        c.r(9) == id && c.r(6) == (c.r(8) == 1 ? fullName : shortName), "Published name");
            return 1;
        case 0x100d6af0:
            require(c.r(3) == id && c.r(4) == Word(-12) && c.r(5) == 0x401 && c.r(6) == roleText &&
                        c.r(7) == 200 && c.r(8) == 12 && c.r(9) == 1, "Role from traits and position");
            return 0x1fe;
        case 0x107189d0:
            require(c.r(3) == 11, "Month name without the archived year");
            return monthText;
        case 0x10727890:
            if (c.r(3) == roleText) require(overrideRole && c.r(4) == pool + 0x226, "Special role label");
            else {
                require(c.r(3) == output && c.r(4) == pool + pattern(), "Monthly news template");
                c.put32(output, c.r(4));
            }
            return 2;
        case 0x1074b830:
            require(c.r(3) == box && c.r(4) == output, "Set article text");
            c.put32(box, c.u32(output));
            return 0;
        case 0x100cbde0:
            require(c.r(3) == people + 112 * id && c.r(4) == 100 && c.r(5) == 101 && c.r(6) == 102 &&
                        !c.r(7), "Verify current occupant before adding the staff links");
            return link ? 0x101 : 0x100;
        default: {
            require(target == 0x1074bab0 && c.r(3) == box, "Add text link");
            auto index = c.u32(box + 4);
            c.put32(box + 4, index + 1);
            if (team != Word(-1) && index-- == 0) {
                require(c.r(5) == 2005 && c.r(6) == club && c.r(4) == club + 0x221, "Club link");
            } else if (link && index < 2) {
                require(c.r(5) == 2007 && c.r(6) == people + id * 112 &&
                            c.r(4) == (index ? shortName : fullName), "Name links");
            } else {
                require(c.r(5) == 2004 && c.r(6) == prize &&
                            c.r(4) == prize + (index % 2 ? 0x16 : 0x30), "Award links");
            }
            return 0;
        }
        }
    }
};

void descriptions() {
    auto run = [](Article article, bool interrupt = false) {
        auto s = article.state();
        const Reply service = [&](State& state, Word target, unsigned i) { return article.reply(state, target, i); };
        auto after = suite.compare(*s, owner::describe, {.reply = service, .repeat_unobserved = true});
        Cpu c(*after);
        require(c.u32(box) == pool + article.pattern() && c.u32(box + 4) ==
                    2u + 2 * article.link + (article.team != Word(-1)), "Headline or article and its links");
        if (interrupt)
            for (unsigned i = 1; i <= 26; ++i) suite.compare(*s, owner::describe, {.reply = service, .stop_at = i});
    };
    for (Word team : {4u, Word(-1)}) for (bool staff : {false, true}) for (bool special : {false, true})
        for (bool swap : {false, true}) for (bool link : {false, true}) for (Word variant : {0u, 1u, 2u})
            run({3, variant, team, true, staff, special, swap, link},
                team == 4 && !staff && !special && swap && link && variant == 1);
    for (Word variant : {0u, 1u, 2u}) for (Word i = 0; i < 6; ++i)
        run({i * (variant + 1), variant, 4, false, false, false, false, true});
    run({Word(-1), 0, Word(-1), false, true, false, false, false});
    const Article bad{3, 255, 4, false, true, false, false, false};
    const Reply service = [&](State& state, Word target, unsigned i) { return bad.reply(state, target, i); };
    suite.compare(*bad.state(), owner::describe, {.reply = service, .zero_divisor = true});
}

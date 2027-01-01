constexpr Word box = fixture + 0x7100, output = fixture + 0x7200, blank = fixture + 0x7400;
constexpr Word frame = stack - 0x4d0, season = frame + 0x58, role = frame + 0x6c,
               bronze = frame + 0x134, silver = frame + 0x1fc, surname = frame + 0x2c4, fullName = frame + 0x38c;

struct Article {
    Word variant = 0, first = 1, id = 1, span = 1;
    bool three = true, attached = true, detailed = true;
    bool staff = false, special = false, featured = false, current = true;

    auto state() const {
        auto s = story(Audience::division, true, true, false);
        s->pc = 0x1044d690;
        Cpu c(*s);
        c.put32(toc - 0x7bb8, output);
        c.put32(toc - 0x49f0, blank);
        c.put32(toc - 0x6c68, cells + 40);
        c.put32(cells + 40, featured ? 1 : 2);
        c.put32(prize, 1);
        c.put8(prize + 0x63, 0xff);
        c.put8(prize + 0x64, 0xfa);
        c.put8(teams + 4 * 584 + 0x23b, 0x8f);
        c.put8(award + 32, span);
        c.set({{4, media}, {5, box}, {6, detailed ? 0x80000001u : 0x100u}});
        const Word fields[]{51, 71, 0x10007d2, first, 2, 3, id, attached ? 4u : Word(-1), 11, 12, 13, 2,
                            attached ? 5u : Word(-1), special ? 0x420eau : 0x420e9u, 21, 22, 23,
                            three ? 3u : Word(-1), attached ? 6u : Word(-1), variant, Word(staff), 0x1ffd6, 0x804};
        for (Word i = 0; i < std::size(fields); ++i) c.put32(media + 4 * i, fields[i]);
        for (Word i = 0; i < 200; ++i) c.put8(blank + i, 0xaa ^ i);
        return s;
    }

    Word pattern() const {
        if (!detailed) {
            constexpr Word forms[]{0x11ca, 0x11f9, 0x1254, 0x1283, 0x12b3, 0x1189};
            const int sum = int(id) + 2 / std::max(1, int(std::int8_t(variant)));
            return featured || sum < 0 ? forms[5] : forms[sum % 6];
        }
        if (staff || special || featured || int(first) % 10 == 0) return 0x2ce;
        constexpr Word forms[2][2][3] = {
            {{0xc63, 0xeac, 0x10c1}, {0xb60, 0xd72, 0xfb6}},
            {{0x4ed, 0x7b8, 0xa54}, {0x3af, 0x637, 0x906}}};
        return forms[three][attached][std::min(2u, variant)];
    }

    Word reply(State& state, Word target, unsigned i) const {
        Cpu c(state);
        switch (target) {
        case 0x102cb570:
            require(c.r(3) == media && c.r(4) == i + 1 && i <= 21, "Read annual fields in order");
            return c.u32(media + 4 * c.r(4));
        case 0x100d6300:
            require(!staff && !special && c.r(3) == Word(-42) && c.r(4) == role &&
                        c.r(5) == 200 && c.r(6) == 1, "Position label");
            return 7;
        case 0x100cb590: {
            const auto at = c.r(6);
            const Word n = at == silver ? 1 : at == bronze ? 2 : 0;
            require(c.r(3) == (n ? n * 10 + 1 : first) && c.r(4) == n * 10 + 2 && c.r(5) == n * 10 + 3 &&
                        c.r(7) == 200 && c.r(8) == (at == surname ? 5u : 1u) && c.r(9) == (n ? n + 1 : id) &&
                        (n || at == surname || at == fullName), "Names from the published podium");
            return 1;
        }
        case 0x1077b720:
            require(c.r(3) == season && c.r(4) == pool + (span ? 0x2c3 : 0x2cb) &&
                        c.r(5) == Word(2002 - std::int8_t(span)) && (!span || c.r(6) == 2), "Year or season range");
            return 7;
        case 0x100d6af0:
            require(c.r(3) == id && c.r(4) == Word(-42) && c.r(5) == 0x804 && c.r(6) == role &&
                        c.r(7) == 200 && c.r(8) == 7 && c.r(9) == 1, "Role from traits and position");
            return 0x1fe;
        case 0x10727890:
            require(c.r(3) == output && c.r(4) == pool + pattern(), "Annual news template");
            if (pattern() == 0x2ce)
                require(c.r(7) == fullName && c.r(8) == prize + 0x30 && c.r(9) == season && c.r(10) == silver,
                        "Short form does not pass third place");
            c.put32(output, c.r(4));
            return 2;
        case 0x1074b830:
            require(c.r(3) == box && c.r(4) == output, "Assign article");
            c.put32(box, c.u32(output));
            return 0;
        case 0x100cbde0: {
            const auto n = (c.r(5) - 2) / 10;
            require(n <= 2 && c.r(3) == people + (n ? n + 1 : id) * 112 && c.r(4) == (n ? n * 10 + 1 : first) &&
                        c.r(6) == n * 10 + 3 && !c.r(7), "Current name comparison");
            return current ? 0x101 : 0x100;
        }
        default: {
            require(target == 0x1074bab0 && c.r(3) == box, "Annual link");
            const auto label = c.r(4);
            Word bit;
            if (c.r(5) == 2005) {
                const Word n = (c.r(6) - teams) / 584 - 4;
                require(n <= 2 && label == c.r(6) + 0x221, "Club link");
                bit = 1 << n;
            } else if (c.r(5) == 2007) {
                const Word n = label == silver ? 1 : label == bronze ? 2 : 0;
                require(c.r(6) == people + (n ? n + 1 : id) * 112 && (n || label == fullName || label == surname),
                        "Staff link");
                bit = label == fullName ? 8 : 16 << n;
            } else {
                require(c.r(5) == 2004 && c.r(6) == prize && (label == prize + 0x30 || label == prize + 0x16),
                        "Award link");
                bit = label == prize + 0x30 ? 128 : 256;
            }
            require(!(c.u32(box + 4) & bit), "One link per label");
            c.put32(box + 4, c.u32(box + 4) | bit);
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
        const Word clubLinks = article.attached ? (article.special ? 3 : 7) : 0;
        const Word nameLinks = article.current ? (article.three && !article.special ? 120 : 56) : 0;
        require(c.u32(box) == pool + article.pattern() && c.u32(box + 4) == (384 | clubLinks | nameLinks),
                "Rendered story and independent links");
        if (interrupt)
            for (unsigned i = 1; i <= 41; ++i) suite.compare(*s, owner::describe, {.reply = service, .stop_at = i});
    };
    for (Word variant : {0u, 1u, 2u, 255u}) {
        for (bool three : {false, true}) for (bool team : {false, true}) for (bool current : {false, true})
            run({.variant = variant, .three = three, .attached = team, .current = current},
                three && team && current && variant == 1);
        for (Word id = 0; id < 6; ++id) run({.variant = variant, .id = id, .span = 0, .detailed = false});
    }
    run({.id = Word(-3), .detailed = false});
    run({.detailed = false, .featured = true});
    run({.featured = true});
    run({.special = true});
    run({.staff = true});
    for (Word first : {0u, 9u, 10u, 11u, Word(-1), Word(-8), Word(-10)}) run({.first = first, .span = 255});
}

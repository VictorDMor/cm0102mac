constexpr Word document = fixture + 0x11000, text = fixture + 0x12000;
auto story(Word first, Word last, Word number, Word detail) {
    auto s = publication(0x1044b910);
    Cpu c(*s);
    c.set({{4, news}, {5, document}, {6, detail}});
    c.put32(toc - 0x7bb8, text);
    c.put8(league + 100, 0xfb);
    c.put8(club + 584 + 0x23b, 0x80);
    c.put32(news + 16, 0x12340000 | first);
    c.put32(news + 20, 0x43210000 | last);
    c.put32(news + 24, 0x11dd0000 | number);
    c.put32(news + 28, 1);
    for (Word i = 0; i < 3; ++i) {
        const auto at = news + 32 + 16 * i;
        c.put32(at, i + 1);
        for (Word j : {4, 8, 12}) c.put32(at + j, 300 + i * 10 + j);
    }
    return s;
}

const Reply describe = [](State& s, Word target, unsigned) -> Word {
    Cpu c(s);
    const Word frame = stack - 0x360;
    switch (target) {
    case 0x102cb570:
        require(c.r(3) == news && c.r(4) >= 2 && c.r(4) < 18, "Read only populated story slots");
        return c.u32(news + 8 + c.r(4) * 4);
    case 0x100cb590:
        require(c.r(6) == frame + 184 + 200 * (c.r(9) - 1) && c.r(7) == 200 && c.r(8) == 1, "Player label");
        c.put8(c.r(6), 64 + c.r(9));
        break;
    case 0x1077b720:
        require(c.r(3) == frame + 112 && c.r(5) == c.u16(news + 18), "First year");
        if (c.r(4) == pool + 0x20e) require(c.r(6) == c.u16(news + 22) % 100, "Last two year digits");
        else require(c.r(4) == pool + 0x216, "Single year");
        break;
    case 0x10746a70:
        require(c.r(4) == frame + 132 && c.r(5) == 50 && c.r(6) == 1, "Group size in words");
        c.put8(c.r(4), 'q');
        break;
    case 0x10746760:
        require(c.r(3) == 'q', "Uppercase initial");
        return 'Q';
    case 0x10727890:
        require(c.r(3) == text, "Localized story");
        c.put32(text, c.r(4) - pool);
        if (c.r(4) == pool + 0x4d3)
            require(c.r(5) == Word(-128) && c.r(6) == c.r(5) && c.r(7) == Word(-5) && c.r(8) == c.r(7) &&
                        c.u8(c.r(9)) == 'Q' && c.r(10) == club + 584 + 0x221 &&
                        c.u32(frame + 56) == league + 48 && c.u32(frame + 60) == frame + 112, "Group arguments");
        break;
    case 0x1074b830:
        require(c.r(3) == document && c.r(4) == text, "Set document");
        break;
    case 0x100cbde0:
        require(c.r(3) == staff + 112 * (1 + (c.r(4) - 304) / 10) && c.r(5) == c.r(4) + 4 &&
                    c.r(6) == c.r(5) + 4 && !c.r(7), "Validate identity");
        return c.r(3) == staff + 224 ? 0x100 : 0x101;
    default:
        require(target == 0x1074bab0 && c.r(3) == document, "Add document link");
        if (c.r(5) == 2004) require(c.r(4) == league + 48 && c.r(6) == league, "Award link");
        else if (c.r(5) == 2005) require(c.r(6) == club + 584 && c.r(4) == c.r(6) + 0x221, "Club link");
        else require(c.r(5) == 2007 && c.r(6) == staff + 112 * (c.u8(c.r(4)) - 64), "Player link");
        c.put32(document, c.u32(document) + 1);
    }
    return 0x12345678;
};

void descriptions() {
    for (Word number : {0, 1, 2, 3, 4, 11, 255}) for (Word detail : {0x100, 0x101}) {
        for (Word last : {2000, 2001, 65535}) {
            auto s = story(2000, last, number, detail);
            auto after = suite.compare(*s, owner::describe, {.reply = describe, .repeat_unobserved = true});
            Cpu c(*after);
            const Word pattern = number == 1 ? 0x219 : number == 2 ? 0x2d3 : number == 3 ? 0x3bd : 0x4d3;
            const Word links = number == 0 || number == 255 ? 0 : number == 3 ? 2 : 1;
            require(c.u32(text) == (detail & 1 ? pattern : 0x5ac) &&
                        c.u32(document) == 1 + (detail & 1 ? links : 0), "Story length and current links");
        }
    }
    for (Word number : {3, 4}) {
        auto s = story(1999, 2001, number, 1);
        const unsigned calls = number == 3 ? 28 : 11;
        for (unsigned i = 1; i <= calls; ++i)
            suite.compare(*s, owner::describe, {.reply = describe, .stop_at = i});
    }
}

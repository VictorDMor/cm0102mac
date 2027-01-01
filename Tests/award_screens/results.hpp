constexpr Word top = fixture + 0x3700, bottom = fixture + 0x3704, ink = fixture + 0x3800,
               buffer = fixture + 0x6000, club = fixture + 0x7200, grid = fixture + 0x7900;

auto table(Word entry) {
    auto s = input(entry);
    Cpu c(*s);
    c.set({{3, top}, {4, bottom}});
    c.put32(top, 170);
    c.put32(bottom, 535);
    c.put32(toc - 0x7bb8, buffer);
    c.put32(toc - 0x7be8, groups - 20);
    c.put32(toc - 0x7be4, groups - 16);
    c.put32(toc - 0x7be0, groups - 12);
    c.put32(groups - 20, club);
    c.put32(groups - 16, 100);
    c.put32(groups - 12, person);
    for (Word i = 0; i < 8; ++i) {
        c.put32(toc - 0x7bdc + i * 4, ink + 2 * i);
        c.put16(ink + 2 * i, 0x7180 + i);
        c.put32(person + 112 * i, i == 4 ? 84 : i);
    }
    c.put32(toc - 0x7bec, ink + 16);
    c.put16(ink + 16, 0x8210);
    c.put32(person + 112 + 36, club);
    c.put32(person + 112 * 2 + 36, club + 584);
    c.put32(person + 112 * 2 + 32, club);
    c.put32(person + 112 * 3 + 32, club + 584);
    return s;
}

struct Cells {
    Word height = 18;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x1073ef70: return award;
        case 0x1076d470: return height;
        case 0x107198c0:
            require(c.r(3) == display && c.r(4) == 110 && c.r(6) == 780, "History grid");
            c.put32(marked, c.r(10));
            return grid;
        case 0x107189d0: return fixture + 20 * c.r(3);
        case 0x1014c2e0: return c.r(3) == club ? 0x180 : 0x100;
        case 0x100caeb0: case 0x1077b720: case 0x10727890: return 0x800 + i;
        case 0x107444e0: case 0x107445a0: {
            require(c.r(3) == manager && c.r(4) == grid && c.r(5) < 4 && c.r(6) < 64, "Cell");
            const auto cell = marked + 16 + 32 * c.r(6) + 8 * c.r(5);
            c.put32(cell, c.u32(c.sp() + 0x38));
            if (target == 0x107444e0) c.put32(cell + 4, c.u32(c.sp() + 0x44));
            return i;
        }
        case 0x1074a350: c.put32(marked + 4, c.r(9)); return 0;
        default: throw std::runtime_error("Unknown cell call " + hex_address(target));
        }
    }
};

void monthly() {
    auto s = table(0x100011d0);
    Cpu c(*s);
    c.put32(award + 32, Word(-1));
    auto empty = check(*s, owner::monthlyHistory, Cells{});
    require(Cpu(*empty).u32(marked + 4) == 19, "Empty message");
    suite.compare(*s, owner::monthlyHistory, {.reply = Cells{0}, .zero_divisor = true});
    for (Word i = 0; i < 6; ++i) {
        const Word row = award + 32 + i * 12;
        c.put32(row, i == 5 ? Word(-1) : i);
        c.put32(row + 4, i % 2 ? Word(-1) : 0);
        c.put8(row + 8, i + 2);
    }
    for (Word count : {0, 6, 255}) {
        c.put8(award + 176, count);
        auto result = check(*s, owner::monthlyHistory, Cells{});
        Cpu out(*result);
        require(out.u32(marked) == 19, "Available monthly rows");
        for (Word i = 0; i < 6; ++i) {
            const auto cell = marked + 16 + 32 * i;
            const bool shown = count == 6 && i != 5;
            const bool accent = i == 1 || i == 2 || i == 4;
            require(out.u32(cell + 8) == (shown ? (accent ? 0x7183u : 0x7185u) : 0u) &&
                    out.u32(cell + 12) == (shown ? person + i * 112 : 0) &&
                    out.u32(cell + 20) == (shown && i % 2 == 0 ? club : 0), "Monthly award links");
        }
    }
    suite.compare(*s, owner::monthlyHistory, {.reply = Cells{0}, .zero_divisor = true});
    auto live = suite.compare(*s, owner::monthlyHistory,
                              {.reply = Cells{}, .change = replace(award + 176, award + 176, 0x01000000)});
    require(Cpu(*live).u32(marked + 28) == person, "Live monthly count");
    c.set(3, missing);
    suite.compare(*s, owner::monthlyHistory, {.reply = Cells{}, .fault = true});
}

constexpr Word records = fixture + 0x7a00, firstSeason = fixture + 0x8000;
struct ArchiveCells : Cells {
    Word count = 5, invalid = 6, smallHeight = 18;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x1044d210: return count ? records : 0;
        case 0x10738e30: {
            const auto row = c.u32(records + 12);
            if (row == count) return 0;
            c.put32(records + 12, row + 1);
            return firstSeason + 80 * row;
        }
        case 0x10738c20: c.put32(marked + 8, 1); return 0;
        case 0x10744390: case 0x100cb590: return 0;
        case 0x1076d470: return c.r(3) == 2 ? smallHeight : height;
        case 0x107467a0: return pool + 24 * c.r(3);
        case 0x100cbde0: return c.r(3) == person + 112 * invalid ? 0x100 : 0x80;
        default: return Cells::operator()(s, target, i);
        }
    }
};

void annual() {
    auto s = table(0x10000710);
    Cpu c(*s);
    const auto fn = owner::annualHistory;
    ArchiveCells reply;
    reply.count = 0;
    auto empty = check(*s, fn, reply);
    require(Cpu(*empty).u32(marked + 4) == 19, "Empty annual history");
    reply.height = 0;
    suite.compare(*s, fn, {.reply = reply, .zero_divisor = true});
    reply.height = 18;
    const auto place = [&](Word at, Word id) {
        c.put32(at + 4, id == 7 ? Word(-1) : id + 20);
        c.put32(at + 8, 30 + id);
        c.put32(at + 12, 40 + id);
        c.put32(at + 16, id == 5 ? Word(-1) : id);
        c.put32(at + 20, 10 + id);
        c.put32(at + 24, id % 2 ? Word(-1) : 0);
    };
    // Zero is a valid staff and club ID. Include a lost identity,
    // a stale but in-range ID and a row with no stored winner.
    for (Word i = 0; i < 9; ++i) {
        c.put16(firstSeason + i * 80, 2002 - i);
        place(firstSeason + i * 80, i ? i - 1 : 0);
    }
    reply.count = 1;
    for (Word i = 0; i < 3; ++i) place(firstSeason + 24 * i, i);
    auto podium = check(*s, fn, reply);
    Cpu latest(*podium);
    require(latest.u32(firstSeason + 16) == 2 && latest.u32(top) == 285 && latest.u32(marked + 8) == 1,
            "Latest bronze and released list");
    reply.smallHeight = 0;
    suite.compare(*s, fn, {.reply = reply, .zero_divisor = true});
    reply.smallHeight = 18;
    reply.count = 9;
    for (Word i = 0; i < 8; ++i) {
        c.put8(award + 32, i & 1);
        c.put8(award + 33, i & 2);
        for (Word rank = 0; rank < 3; ++rank) place(firstSeason + rank * 24, (i + rank) % 8);
        auto result = check(*s, fn, reply);
        Cpu out(*result);
        require(out.u32(records + 12) == 9 && out.u32(marked + 8) == 1, "Season iteration");
        for (Word row = 0; row < 7; ++row) {
            const auto at = marked + 16 + 32 * row + 12;
            require(out.u32(at) == (row >= 5 ? 0 : person + 112 * row), "Saved name link");
        }
    }
    c.put16(firstSeason, 1999);
    reply.count = 1;
    reply.invalid = 0;
    auto stale = check(*s, fn, reply);
    require(!Cpu(*stale).u32(marked + 16 + 32 + 12), "Stale name has no link");
    auto live = suite.compare(*s, fn, {.reply = reply, .change = replace(firstSeason + 4, firstSeason + 4, 21)});
    require(Cpu(*live).u32(top) == 285, "Live season details");
    c.put32(groups - 12, missing);
    suite.compare(*s, fn, {.reply = reply, .fault = true});
}

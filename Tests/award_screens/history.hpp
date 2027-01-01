constexpr Word other = fixture + 0x8100;
void competitions(Cpu& c, std::initializer_list<Word> linked) {
    c.put16(category + 8, linked.size());
    Word n = 0;
    for (Word competition : linked) {
        const auto item = n == 0 ? award : other + 64 * (n - 1);
        c.put32(list + 4 * n, item);
        c.put32(item + 8, subject + n * 104);
        c.put32(item + 12, competition);
        c.put32(item + 16, 2);
        c.put32(item + 20, n++);
    }
}

struct Choices : Title {
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10739890: case 0x10768810: case 0x1077b720: case 0x10769b60: return i;
        case 0x10744430: return 21;
        case 0x107198c0: return grid;
        case 0x10719740: {
            require(c.r(3) == display && c.u32(c.sp() + 0x60) == grid, "Award choice destination");
            const Word count = c.u32(marked);
            require(count < 10, "Menu capacity");
            c.put32(marked + 4 + 4 * count, c.u32(c.sp() + 0x5c));
            c.put32(marked, count + 1);
            return 0;
        }
        default: return Title::operator()(s, target, i);
        }
    }
};

void menu() {
    auto s = page(0x10002e10);
    Cpu c(*s);
    const auto fn = owner::awardMenu;
    c.set({{3, 0}, {4, 102}, {5, 103}, {6, 1}});
    auto failed = check(*s, fn, Choices{});
    require(!Cpu(*failed).u8(stateFlag), "Missing menu selection");
    c.set(3, award);
    competitions(c, {comp, comp});
    auto hidden = check(*s, fn, Choices{});
    require(!Cpu(*hidden).r(3), "One competition");
    competitions(c, {comp, comp, comp, comp + 108, comp + 108, 0, 0, 0, comp + 216});
    for (Word offset : {0, 1, 2}) {
        c.set(3, c.u32(list + 4 * offset));
        auto result = check(*s, fn, Choices{});
        Cpu out(*result);
        require(out.r(3) && out.u32(marked) == 4 &&
                out.u32(marked + 4) == c.r(3) &&
                out.u32(marked + 8) == c.u32(list + 4 * (offset == 2 ? 3 : 3 + offset)) &&
                out.u32(marked + 12) == c.u32(list + 4 * (5 + offset)) &&
                out.u32(marked + 16) == c.u32(list + 4 * 8), "Competition-relative award index");
    }
    c.put32(award + 12, 0);
    check(*s, fn, Choices{});
    suite.compare(*s, fn, {.reply = Choices{}, .change = replace(award + 12, award + 12, comp)});
    c.put32(category + 4, missing);
    suite.compare(*s, fn, {.reply = Choices{}, .fault = true});
}

struct HistoryPage : Choices {
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10002e10: case 0x10168a00: case 0x1077dbf0: return 1;
        case 0x10781320:
            require(c.r(12) == pool + 0x100 && c.r(3) == category && c.r(4) == award, "Award group callback");
            c.put32(c.sp() + 20, toc);
            return 0;
        case 0x10000710: case 0x100011d0: case 0x10001500:
            require(c.u32(c.r(4)) == 535 && c.r(2) == toc, "Body limits and TOC");
            c.put32(marked + 64, c.u32(c.r(3)));
            c.put32(marked + 68, target);
            return 1;
        default: return Choices::operator()(s, target, i);
        }
    }
};

void history() {
    auto s = page(0x10000180);
    Cpu c(*s);
    const auto fn = owner::buildHistory;
    c.put32(category, pool);
    c.put32(pool + 24, pool + 0x100);
    for (Word kind : {0, 1, 2, 255}) {
        c.put8(award + 4, kind);
        for (Word scenario : {0, 1, 2, 3, 4, 5}) {
            HistoryPage page;
            const auto competition = scenario <= 2 ? comp : 0;
            const bool several = scenario % 2 == 0;
            c.put8(category + 20, scenario == 3 ? 1 : 2);
            competitions(c, {competition, comp + 108, several ? competition : comp + 216});
            if (!scenario) {
                // In group one the menu uses full names.
                c.put32(groups + 4, category);
                c.put32(award + 16, 1);
                c.put32(other + 64 + 16, 1);
            }
            c.put32(award + 36, scenario == 1 ? 0 : shortlist);
            c.put16(shortlist + 4, scenario == 2 ? 0 : 4);
            page.background = scenario == 0;
            page.lock = scenario % 2;
            auto result = check(*s, fn, page);
            Cpu out(*result);
            const bool nominees = kind == 1 && scenario != 1 && scenario != 2;
            require(out.u32(marked) == (several ? 2 : 0), "Menu visibility");
            require(out.u32(marked + 68) == (kind == 0 ? 0x10001500u : kind == 1 ? 0x10000710u :
                    kind == 2 ? 0x100011d0u : 0u), "History by type");
            if (kind != 255)
                require(out.u32(marked + 64) == (nominees || several ? 170 : 145), "Shared toolbar height");
        }
    }
    auto live = suite.compare(*s, fn, {.reply = HistoryPage{}, .change = replace(award + 4, award + 4, 0x02000000)});
    require(Cpu(*live).u32(marked + 68) == 0x100011d0, "Live history type");
    c.put32(category, missing);
    suite.compare(*s, fn, {.reply = HistoryPage{}, .fault = true});
}

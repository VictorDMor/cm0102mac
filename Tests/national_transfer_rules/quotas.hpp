namespace quotas {
using namespace owner;
constexpr Word contest = fixture + 0x5100, competition = fixture + 0x5200, tier = fixture + 0x5300;

void checkRule(Word entry, Rewrite fn, bool nullable = false) {
    auto source = input(entry, random);
    Cpu c(*source);
    c.set({{4, contest}, {5, marked}});
    c.put32(contest + 20, competition);
    c.put32(contest + 28, clubs);
    c.put32(clubs + 48, tier);
    c.put32(tier, 12);
    c.put16(contest + 44, 2003);
    Word next = cells + 48;
    for (const auto& [slot, id] : std::initializer_list<std::pair<int, int>>{
             {-0x7aa8, 11}, {-0x67c0, 12}, {-0x6808, 11}, {-0x690c, 12}, {-0x6a74, 11}, {-0x6a94, 12},
             {-0x6a6c, 13}, {-0x675c, 11}, {-0x7488, 12}, {-0x6964, 11}, {-0x6ac8, 11}, {-0x6868, 11},
             {-0x67b0, 11}, {-0x68e0, 11}, {-0x6a0c, 11}}) {
        c.put32(toc + slot, next);
        c.put32(next, id);
        next += 4;
    }
    const auto fill = [](State& state, Word target, unsigned index) {
        Cpu in(state);
        require(index == 1 && target == 0x10778300 && in.r(3) == marked && in.r(4) == Word(-1) && in.r(5) == 44,
                "Initialize 44 quota bytes");
        for (Word i = 0; i < 44; ++i) in.put8(marked + i, 0xff);
        return marked;
    };
    const auto run = [&](Word id, Word league, Word year = 2003) {
        c.put32(contest, id);
        c.put32(competition, league);
        c.put16(contest + 44, year);
        return suite.runCase(*source, fn, fill);
    };
    auto initial = run(11, 11);
    if (nullable) {
        c.set(4, 0);
        suite.runCase(*source, fn, fill);
        c.set(4, contest);
    }
    if (fn == squadQuotas<spain>) {
        for (Word id : {11, 12, 10}) for (Word year : {1999, 2000, 2001, 2002, 2003}) {
            auto out = run(id, 11, year);
            const Word limit = year == 2000 ? 4 : id != 10 || year == 2001 || year == 2002 ? 3 : 2;
            require(Cpu(*out).u8(marked + 5) == limit, "Spanish division and season");
        }
    } else if (fn == squadQuotas<turkey>) {
        for (Word id : {12, 13, 14}) {
            auto out = run(id, 11);
            Cpu got(*out);
            require(got.u8(marked + 2) == (id == 12 ? 6 : id == 13 ? 0 : 255), "Turkish league quota");
            if (id == 14) require(got.u8(marked + 22) == 21 && !got.u8(marked + 23) && got.u32(marked + 40) == 11,
                                  "Turkish age quota");
        }
        run(14, 10);
    } else if (fn == squadQuotas<scotland>) {
        Cpu got(*initial);
        require(got.u8(marked + 22) == 21 && got.u8(marked + 23) == 3 && got.u32(marked + 40) == 11, "Scottish home tier");
        c.put32(tier, 13);
        run(11, 11);
        c.put32(clubs + 48, 0);
        run(11, 11);
        run(11, 12);
        run(11, 13);
    } else {
        run(12, 12);
        run(13, 13);
    }
    auto changed = suite.compare(*source, fn, {.reply = fill, .on_write = replace(marked + 43, marked + 40, 0x01234567)});
    require(Cpu(*changed).sp() == stack, "Restore caller");
    c.set(1, missing);
    suite.compare(*source, fn, {.reply = fill, .fault = true});
}

void check() {
    checkRule(0x105bdae0, squadQuotas<argentina>);
    checkRule(0x106bcca0, squadQuotas<australia>);
    checkRule(0x105be150, squadQuotas<belgium>);
    checkRule(0x105bea00, squadQuotas<brazil>, true);
    checkRule(0x106bcfd0, squadQuotas<croatia>);
    checkRule(0x105beac0, squadQuotas<denmark>);
    checkRule(0x105becd0, squadQuotas<england>);
    checkRule(0x106bd590, squadQuotas<finland>);
    checkRule(0x105bfd20, squadQuotas<france>);
    checkRule(0x105c0950, squadQuotas<germany>, true);
    checkRule(0x106bd770, squadQuotas<greece>, true);
    checkRule(0x105c1070, squadQuotas<holland>);
    checkRule(0x106bda40, squadQuotas<ireland>);
    checkRule(0x105c1920, squadQuotas<italy>);
    checkRule(0x105c2300, squadQuotas<japan>);
    checkRule(0x106be110, squadQuotas<northernIreland>);
    checkRule(0x105c2670, squadQuotas<norway>);
    checkRule(0x106be510, squadQuotas<poland>);
    checkRule(0x105c31c0, squadQuotas<portugal>, true);
    checkRule(0x106be8b0, squadQuotas<russia>, true);
    checkRule(0x105c33c0, squadQuotas<scotland>);
    checkRule(0x105c3990, squadQuotas<spain>);
    checkRule(0x105c40e0, squadQuotas<sweden>);
    checkRule(0x106beb40, squadQuotas<turkey>);
    checkRule(0x105e03a0, squadQuotas<usa>, true);
    checkRule(0x106bef50, squadQuotas<wales>);
}
} // namespace quotas

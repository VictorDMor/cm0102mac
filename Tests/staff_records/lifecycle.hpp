constexpr Word clubCount = staffCount + 8, oddName = fixture + 0x14100, evenName = oddName + 20, tries = oddName + 40;

auto freshInput() {
    auto s = input(0x10381110);
    Cpu c(*s);
    c.set(4, 0);
    c.put32(toc - 0x7b50, clubCount);
    c.put32(toc - 0x7be0, active);
    c.put32(active, people);
    c.put32(clubCount, 3);
    c.put32(staffCount, 7);
    c.put32(profiles, 4);
    c.put32(toc - 0x4d8c, oddName);
    c.put32(toc - 0x4d90, evenName);
    c.put32(oddName, 0x02414300);
    c.put32(evenName, 0x02424400);
    c.put32(object + 20, 0x11112222);
    for (Word i = 0; i <= 6; ++i) {
        c.put32(coach(i), 6 - i);
        for (Word job : {32, 36}) {
            c.put32(coach(i) + job, i == 2 ? 0 : team(0));
            c.put8(coach(i) + (job == 32 ? 96 : 98), i == 0 ? 4 : i == 4 ? 12 : 5);
        }
        c.put32(coach(i) + 28, i == 3 ? 0 : profile + 4 * i);
        c.put32(profile + 4 * i, i % 4);
    }
    return s;
}

struct LifeService {
    Word failure = 0, loaded = 0, retries = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        auto next = [&](Word at) {
            auto value = c.u32(at);
            c.put32(at, value + 1);
            return value;
        };
        switch (target) {
        case 0x107156f0:
            require(c.r(4) == 13 && c.r(5) == 11 && c.r(6) == 1975 && c.r(7) == Word(-1), "Default date");
            dates(c, c.r(3), 346, 1975);
            return c.r(3);
        case 0x1077fee0:
            require(c.u8(c.r(5)) == 4 && c.u32(c.r(5) + 1) == 0x41424344 && c.r(6) == c.sp() + 0xdc,
                    "Lookup name and result buffer");
            c.put32(c.sp() + 20, toc);
            c.set(2, missing);
            return next(tries) < retries ? 0xffff : 0xabcd0000;
        case 0x10727890: require(c.r(4) == pool || c.r(4) == pool + 10, "Retry prompt"); return c.r(3);
        case 0x10769b60: if (c.r(5) == 1) return 0; break;
        case 0x10773520:
            require(c.r(3) == 8, "File object size");
            if (auto i = next(tries + 4); failure != i + 1) return i ? otherFile : staffFile;
            return 0;
        case 0x10746280:
            require(c.r(3) == pool + 0x37 && (c.r(4) == pool + 0x40 || c.r(4) == pool + 0x52), "File path");
            return c.r(4);
        case 0x10748bb0:
            require(c.r(5) == (c.r(3) == staffFile ? 56 : 52), "History payload");
            c.put32(c.r(3) + 4, c.r(5));
            return c.r(3);
        case 0x10775200: require(c.r(3) == 20 && c.r(4) == 220, "Manager rows"); return failure == 3 ? 0 : totals;
        case 0x10775130:
            if (auto i = next(tries + 8); failure != i + 4) return i ? otherIndex : staffIndex;
            return 0;
        case 0x10388e80:
            require(c.r(3) == object && c.r(4) == entryData, "Restore staff from archive");
            c.put32(totals + 140, 13);
            return loaded;
        case 0x10778300:
            require(c.r(4) == Word(-1) && c.r(5) <= 80, "Index sentinel");
            for (Word i = 0; i < c.r(5); ++i) c.put8(c.r(3) + i, 0xff);
            return c.r(3);
        case 0x10748c80: require(c.r(4) == 1, "History owns files"); return c.r(3);
        case 0x10775170: return 0;
        case 0x107735a0: require(c.r(3) == object, "Release owner last"); c.put8(running, 0); return 0;
        }
        return service(s, target, n);
    }
};
void lifetimeChecks() {
    constexpr auto build = owner::construct, release = owner::destroy;
    {
        auto s = freshInput();
        Cpu c(*s);
        auto run = [&](LifeService service = {}) {
            return suite.compare(*s, build, {.reply = service, .repeat_unobserved = true});
        };
        auto normal = run({.retries = 2});
        Cpu o(*normal);
        require(o.r(3) == object && !o.u32(object + 20) && o.u32(object) == staffFile &&
                o.u32(object + 4) == otherFile && o.u32(tries) == 3, "Retry and initialize both files");
        require(o.i32(season(19) + 140) == -1 && o.i32(season(19) + 120) == -1 &&
                o.u32(season(0) + 140) == 2 && o.u8(season(0) + 188) && o.u8(season(0) + 189),
                "Reserved human rows and current jobs");
        require(o.i32(staffIndex + 52) == -1 && !o.u32(staffIndex + 56) && o.i32(otherIndex + 20) == -1 &&
                !o.u32(otherIndex + 24), "Two offsets per person and club");
        suite.compare(*s, build, {.reply = LifeService{}, .change = replace(coach(0) + 98, staffCount, 0)});
        c.set(4, entryData);
        for (Word flag : {0u, 1u, 0xf100u, 0xffu}) {
            auto loaded = run({.loaded = flag});
            require(Cpu(*loaded).u32(totals + 140) == (flag & 255 ? 13u : 2u), "Load or seed fresh rows");
        }
        for (Word failure = 1; failure <= 5; ++failure) {
            auto failed = run({.failure = failure});
            require(bool(Cpu(*failed).u8(running)) == (failure < 3), "Only array failures stop construction");
            if (failure >= 3) for (unsigned i = 1; i <= 4; ++i)
                suite.compare(*s, build, {.reply = LifeService{failure}, .stop_at = 6 + failure + i});
        }
        for (unsigned i = 1; i <= 18; ++i)
            suite.compare(*s, build, {.reply = LifeService{.retries = 1}, .stop_at = i});
        c.put32(toc - 0x4d90, missing);
        suite.compare(*s, build, {.reply = LifeService{}, .fault = true, .repeat_unobserved = true});
    }
    {
        auto s = input(0x10381580);
        Cpu c(*s);
        auto run = [&] { return suite.compare(*s, release, {.reply = LifeService{}, .repeat_unobserved = true}); };
        for (Word flag : {0, 0xffff, 0x10001}) {
            c.set(4, flag);
            auto after = run();
            require(Cpu(*after).r(3) == object && bool(Cpu(*after).u8(running)) == (flag != 0x10001), "Delete flags");
        }
        for (unsigned i = 1; i <= 6; ++i) suite.compare(*s, release, {.reply = LifeService{}, .stop_at = i});
        suite.compare(*s, release, {.reply = LifeService{}, .change = replace(object, object + 4, 0)});
        for (Word i : {0, 4, 8, 12, 16}) c.put32(object + i, 0);
        run();
        c.set(3, 0);
        run();
        c.set(3, missing);
        suite.compare(*s, release, {.reply = LifeService{}, .fault = true, .repeat_unobserved = true});
    }
}

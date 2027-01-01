struct Start {
    Word source, loaded;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10444390:
            require(i == 1 && c.r(3) == group, "Initialize base");
            return group;
        case 0x10446b00:
            require(i == 2 && source && c.r(4) == source && c.r(3) == group, "Load archive");
            c.put32(output, 1);
            return loaded;
        case 0x10781320:
            require(c.r(3) == group && c.r(4) == source && c.r(12) == vtable + 64, "Virtual registration");
            c.put32(c.sp() + 20, toc);
            c.set(2, 0);
            c.put32(output + 4, 1);
            return 20;
        default: throw std::runtime_error("Unexpected constructor call");
        }
    }
};

template<const owner::Tournament& spec> void constructor(Word entry, Word id, Word kind, int slot) {
    const auto fn = owner::construct<spec>;
    auto s = input(entry);
    Cpu c(*s);
    c.put32(toc + slot, vtable);
    c.put32(vtable + 8, vtable + 64);
    for (Start run : {Start{0, 0}, Start{file, 0x100}, Start{file, 1}, Start{file, 0x80}}) {
        c.set(4, run.source);
        auto result = suite.compare(*s, fn, {.reply = run, .repeat_unobserved = true});
        Cpu out(*result);
        require(out.r(3) == group && out.r(2) == toc && out.u32(group) == vtable &&
                !out.u32(group + 16) && out.u8(group + 20) == kind && out.u32(group + 24) == id, "Group fields");
        require(out.u32(output) == bool(run.source) && out.u32(output + 4) == !(run.loaded & 255), "Archive decision");
    }
    Start fallback{file, 0};
    for (unsigned i = 1; i <= 3; ++i) suite.compare(*s, fn, {.reply = fallback, .stop_at = i});
    c.put32(toc + slot, missing);
    suite.compare(*s, fn, {.reply = fallback, .change = replace(toc + slot, toc + slot, vtable)});
    suite.compare(*s, fn, {.reply = fallback, .fault = true});
    c.set(2, missing);
    suite.compare(*s, fn, {.reply = fallback, .fault = true});
}

constexpr Word created = fixture + 0x2000;
struct PrizeList {
    unsigned omit;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        c.put32(output, i);
        switch (target) {
        case 0x10775130:
            require(c.r(3) == 4u * c.u16(group + 8), "Array size");
            return omit == 99 ? 0 : awards;
        case 0x10773520: {
            const auto n = c.u32(output + 4) + 1;
            c.put32(output + 4, n);
            return omit == n ? 0 : created + 32 * n;
        }
        case 0x1044cad0:
        case 0x1044a5d0: {
            const auto ptr = c.r(3);
            require(ptr == created + 32 * c.u32(output + 4), "Newly allocated prize");
            for (Word j = 0; j < 7; ++j) c.put32(ptr + j * 4, c.r(4 + j));
            const auto params = c.u32(c.sp() + 0x38);
            if (params) {
                require(params == c.sp() + 0x70 && c.u8(params) == 5 && c.u8(params + 16) == 10, "Legacy criteria");
                for (Word j = 4; j <= 12; j += 4) require(c.u32(params + j) == Word(-1), "Criterion wildcard");
                c.put32(ptr + 28, 1);
            }
            require(c.u32(c.sp() + (target == 0x1044cad0 ? 0x40 : 0x3c)) == file, "Archive passed to prize");
            return 43;
        }
        case 0x10739890: case 0x10768810: case 0x1077b720: case 0x10769b60: return 0;
        default: throw std::runtime_error("Unexpected prize list call");
        }
    }
};

void registration(Word entry, Rewrite fn, std::span<const owner::AwardSpec> list) {
    auto s = input(entry);
    Cpu c(*s);
    c.set(4, file);
    Word cell = fixture + 0x1400;
    for (Word i = 0; i < list.size(); ++i) {
        c.put32(toc + list[i].title, cell + i * 4);
        c.put32(cell + i * 4, 20 + i);
    }
    c.put32(toc - 0x7bc0, cell + 24);
    c.put32(cell + 24, 42);
    for (Word omit = 0; omit <= list.size(); ++omit) {
        auto result = suite.compare(*s, fn, {.reply = PrizeList{omit}, .repeat_unobserved = true});
        Cpu out(*result);
        require(out.u16(group + 8) == list.size() && out.u32(group + 4) == awards, "Registered count");
        Word ordinal = 0;
        for (unsigned i = 0; i < list.size(); ++i) {
            const auto award = out.u32(awards + i * 4);
            if (i + 1 == omit) require(!award, "Empty position after allocation failure");
            else {
                require(out.u32(award) == 11 && out.u32(award + 4) == ordinal++ && out.u32(award + 8) == 20 + i,
                        "Group, compact ordinal and title");
                require(out.u32(award + 20) == (entry == 0x1044c870 ? 42u : Word(-1)), "Competition");
                require(out.u32(award + 28) == (entry == 0x106b2de0 && i == 0), "Selection descriptor");
            }
        }
        if (!omit) for (unsigned i = 1; i <= out.u32(output); ++i)
            suite.compare(*s, fn, {.reply = PrizeList{}, .stop_at = i});
    }
    auto failed = suite.compare(*s, fn, {.reply = PrizeList{99}, .repeat_unobserved = true});
    require(!Cpu(*failed).u8(ready) && !Cpu(*failed).u32(group + 4), "Failed allocation");
    for (unsigned i = 2; i <= 5; ++i) suite.compare(*s, fn, {.reply = PrizeList{99}, .stop_at = i});
    auto live = suite.compare(*s, fn, {.reply = PrizeList{}, .change = replace(group + 24, group + 24, 14)});
    require(Cpu(*live).u32(created + 32) == 14, "Group ID read before allocation");
    for (const auto& award : list) {
        const Word slot = toc + award.title, old = c.u32(slot);
        c.put32(slot, missing);
        suite.compare(*s, fn, {.reply = PrizeList{}, .fault = true});
        c.put32(slot, old);
    }
    c.set(3, missing);
    suite.compare(*s, fn, {.fault = true});
}

void construction() {
    constructor<owner::worldCup>(0x1044c7d0, 0, 4, -0x61ac);
    constructor<owner::europe>(0x105e4dc0, 2, 2, -0x5e4c);
    constructor<owner::legacy>(0x106b2d30, 1, 4, -0x5d9c);
    registration(0x1044c870, owner::registerWorldCup, owner::cupPrizes);
    registration(0x105e4e60, owner::registerEurope, owner::europeanPrizes);
    registration(0x106b2de0, owner::registerLegacy, owner::legacyPrizes);
}

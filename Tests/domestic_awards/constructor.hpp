constexpr Word vtable = fixture + 0x1000, ratings = fixture + 0x1100, ready = fixture + 0x1200,
               nations = fixture + 0x1400, nationalId = fixture + 0x1300, version = fixture + 0x1320;

struct Build {
    Word source, loadResult, fileVersion;
    bool fail;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10444390:
            require(i == 1 && c.r(3) == group, "Initialize base");
            return group;
        case 0x10775550:
            require(c.r(3) == fileVersion, "Version input");
            return fileVersion;
        case 0x10446b00:
            require(c.r(3) == group && c.r(4) == source && source, "Load group");
            c.put32(output + 4, 1);
            return loadResult;
        case 0x10773520:
            require(c.r(3) == 16, "Month history allocation");
            return fail ? 0 : ratings;
        case 0x10443850:
            require(c.r(3) == ratings && !c.r(4), "Empty month history");
            return 0x7100;
        case 0x10781320:
            require(c.r(3) == group && c.r(4) == source && c.r(12) == vtable + 64, "Virtual registration");
            c.put32(c.sp() + 20, toc);
            c.set(2, 0);
            c.put32(output, 1);
            return 11;
        case 0x10739890:
        case 0x10768810:
        case 0x1077b720:
        case 0x10769b60: return 25;
        default: throw std::runtime_error("Unexpected group initializer");
        }
    }
};

template<const owner::Country& country> void constructor(Word entry, Word id, int tableSlot, int nationSlot, bool monthly) {
    const bool versioned = entry == 0x1043e5b0 || entry == 0x106b01d0;
    auto s = input(entry);
    Cpu c(*s);
    c.put32(toc + tableSlot, vtable);
    c.put32(vtable + 8, vtable + 64);
    c.put32(toc + nationSlot, nationalId);
    c.put32(nationalId, 3);
    c.put32(toc - 0x7b98, nations);
    c.put32(nations, fixture + 0x2000);
    c.put32(toc - 0x7b74, version);
    c.put32(toc - 0x7bac, ready);
    c.put8(ready, 1);
    c.put32(toc - 0x7ba8, fixture + 0x900);
    c.put32(toc + country.source, fixture + 0x500);
    const auto fn = owner::construct<country>;
    const auto check = [&](Build test) {
        c.set(4, test.source);
        c.put32(version, test.fileVersion);
        auto actual = suite.compare(*s, fn, {.reply = test, .repeat_unobserved = true});
        Cpu out(*actual);
        const bool read = test.source && (!versioned || test.fileVersion >= 0x3e028);
        const bool loaded = read && (test.loadResult & 255);
        require(out.r(3) == group && out.r(2) == toc && out.u32(group) == vtable && out.u32(group + 24) == id &&
                    out.u8(group + 20) == 1 && out.u32(group + 16) == fixture + 0x2000 + 3 * 296, "National binding");
        require(out.u32(output + 4) == read && out.u32(output) == (!loaded && !test.fail), "Load or register");
        require(out.u8(ready) == !test.fail && out.u32(group + 12) == (monthly && !loaded && !test.fail ? ratings : 0),
                "Failure and monthly allocation");
    };
    check({0, 0, 0, false});
    check({file, 0x80, 0x3e028, false});
    check({file, 0x100, 0x3e028, false});
    if (versioned) check({file, 1, 0x3e027, false});
    if (monthly) check({file, 0, 0x3e028, true});
    const Build rebuild{file, 0, 0x3e028, false};
    const unsigned load = versioned ? 3 : 2;
    c.set(4, file);
    c.put32(version, rebuild.fileVersion);
    for (unsigned i = 1; i <= load + (monthly ? 3 : 1); ++i)
        suite.compare(*s, fn, {.reply = rebuild, .stop_at = i});
    if (monthly) {
        const Build failure{file, 0, 0x3e028, true};
        for (unsigned i = load + 2; i <= load + 5; ++i)
            suite.compare(*s, fn, {.reply = failure, .stop_at = i});
    }
    auto live = suite.compare(*s, fn, {.reply = rebuild, .change = replace(toc + nationSlot, nationalId, 0)});
    require(Cpu(*live).u32(group + 16) == fixture + 0x2000, "Fresh nation index");
    c.put32(toc + nationSlot, missing);
    suite.compare(*s, fn, {.reply = rebuild, .fault = true});
}

void constructorChecks() {
    constructor<owner::argentina>(0x10435880, 3, -0x620c, -0x7508, false);
    constructor<owner::belgium>(0x10439fe0, 4, -0x61fc, -0x7510, false);
    constructor<owner::brazil>(0x1043a840, 5, -0x61f8, -0x7b68, false);
    constructor<owner::denmark>(0x1043c980, 6, -0x61f4, -0x750c, false);
    constructor<owner::england>(0x1043d160, 7, -0x61f0, -0x7a10, true);
    constructor<owner::france>(0x1043e5b0, 9, -0x61ec, -0x7a00, false);
    constructor<owner::germany>(0x1043f350, 10, -0x61e8, -0x7af4, true);
    constructor<owner::holland>(0x1043fe40, 11, -0x61e4, -0x7a28, false);
    constructor<owner::italy>(0x10440c70, 13, -0x61dc, -0x7a14, false);
    constructor<owner::japan>(0x104422a0, 14, -0x61d8, -0x7a24, false);
    constructor<owner::norway>(0x10446d90, 15, -0x61c8, -0x7504, true);
    constructor<owner::portugal>(0x10447af0, 16, -0x61c4, -0x79fc, false);
    constructor<owner::scotland>(0x104483a0, 17, -0x61c0, -0x7a1c, true);
    constructor<owner::spain>(0x10449710, 18, -0x61bc, -0x7a18, false);
    constructor<owner::sweden>(0x10449de0, 19, -0x61b8, -0x7514, false);
    constructor<owner::usa>(0x1044c0b0, 20, -0x61b0, -0x7a20, true);
    constructor<owner::australia>(0x106adfe0, 24, -0x5dbc, -0x7650, true);
    constructor<owner::croatia>(0x106ae880, 23, -0x5db8, -0x7590, false);
    constructor<owner::finland>(0x106aef60, 8, -0x5db4, -0x7594, true);
    constructor<owner::greece>(0x106afa70, 22, -0x5db0, -0x7598, false);
    constructor<owner::ireland>(0x106b01d0, 12, -0x5dac, -0x7574, true);
    constructor<owner::northernIreland>(0x106b0f30, 25, -0x5da8, -0x7578, true);
    constructor<owner::oldFinland>(0x106b1a10, 8, -0x5da4, -0x7594, true);
    constructor<owner::oldFrance>(0x106b2310, 9, -0x5da0, -0x7a00, false);
    constructor<owner::oldIreland>(0x106b32f0, 12, -0x5d98, -0x7574, true);
    constructor<owner::poland>(0x106b3fc0, 21, -0x5d94, -0x75a8, false);
    constructor<owner::russia>(0x106b47e0, 27, -0x5d90, -0x758c, false);
    constructor<owner::turkey>(0x106b4eb0, 26, -0x5d8c, -0x75b0, false);
    constructor<owner::wales>(0x106b5420, 28, -0x5d88, -0x757c, true);
}

// Included in the startup checker's fixture namespace.
void quickStartCases() {
    std::mt19937 random(seed);
    enum class Mode { absent, openFailure, empty, noMatch, saved, create, fail };
    const auto test = [&](Mode mode, bool erase, unsigned stop = 0) {
        auto s = input(0x10341cb0, random());
        constexpr Word file = fixture + 0x4200;
        Cpu c(*s);
        c.set(3, mode == Mode::absent ? 0 : path);
        c.put32(toc - 0x62c8, cell(-0x62c8));
        c.put8(cell(-0x62c8), erase);
        unsigned line = 0, item = 0, opened = 0, closed = 0, lookups = 0, created = 0, removed = 0;
        const auto call = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            const auto base = cpu.sp();
            const auto arg = [&](unsigned i) { return cpu.r(3 + i); };
            if (n == 1) line = 0;
            switch (target) {
            case 0x10739de0:
                require(arg(0) == path && arg(1) == pool + 0x10ab, "Quick start config open");
                ++opened;
                return mode == Mode::openFailure ? 0 : file;
            case 0x10746f80:
                require(arg(0) == file && arg(1) == base + 0x700 && line <= 3, "Quick start line");
                if (mode == Mode::empty || ++line > 3) return 0x100;
                storeText(cpu, arg(1), line == 1 ? "OTHER" : "AUTO_SETUP=One:*");
                return 0x101;
            case 0x10745fc0:
                require(arg(0) == base + 0x700, "Quick start trim");
                return arg(0);
            case 0x107394e0:
                require(arg(2) == 11 && arg(1) == pool + 0x10ad, "Quick start key");
                return line == 1 ? Word(-2) : 0;
            case 0x10739690:
                require(readText(cpu, arg(0)) == "One:*" && arg(1) == base + 0x3f0 && !arg(2), "Quick start mask");
                item = 0;
                storeText(cpu, arg(1), "First.cfg");
                return mode == Mode::noMatch ? 0x101 : 0x100;
            case 0x107397d0:
                require(arg(0) == base + 0x3f0 && item < 2, "Next quick start file");
                storeText(cpu, arg(0), "Second.cfg");
                return ++item == 1 ? 0x100 : 0xff;
            case 0x10739890:
                if (arg(0) == base + 0x3f0) storeText(cpu, arg(3), item ? "Second" : "First");
                return 0;
            case 0x10739b40:
                if (arg(0) == base + 0x1f0) storeText(cpu, arg(0), readText(cpu, arg(3)));
                else storeText(cpu, arg(0), readText(cpu, arg(3)) + readText(cpu, arg(4)));
                return 0;
            case 0x10746280:
                require(arg(0) == pool + 2 && readText(cpu, arg(1)) == (item ? "Second.qst" : "First.qst"),
                        "Quick start output name");
                storeText(cpu, options, "Out:" + readText(cpu, arg(1)));
                return options;
            case 0x1077dbf0:
                storeText(cpu, arg(0), readText(cpu, arg(1)));
                return arg(0);
            case 0x10739d60:
                require(readText(cpu, arg(0)) == (item ? "Out:Second.qst" : "Out:First.qst"), "Quick start existence");
                ++lookups;
                return mode == Mode::saved ? 0x180 : 0x100;
            case 0x10341f50:
                require(readText(cpu, arg(0)) == (item ? "Second.cfg" : "First.cfg") &&
                        readText(cpu, arg(1)) == (item ? "Second" : "First"), "Quick start source and stem");
                ++created;
                return mode == Mode::fail && line == 2 ? 0x100 : 1;
            case 0x107156a0:
                require(arg(0) == base + 0x3f0, "Quick start end search");
                return 0;
            case 0x107766f0:
                require(arg(0) == file && cpu.u8(cell(-0x7bac)) == (mode != Mode::fail), "Quick start close");
                ++closed;
                return Word(-1);
            case 0x10776690:
                require(erase && arg(0) == path, "Quick start config removal");
                ++removed;
                return Word(-1);
            case 0x10768810:
            case 0x1077b720:
            case 0x10769b60: return 0;
            default: throw std::runtime_error("Unexpected quick start service " + hex_address(target));
            }
        };
        check_return(suite, *s, setup_start::prepareQuickStarts, call, stop);
        if (stop) return;
        require(opened == 2 * (mode != Mode::absent) && closed == 2 * (mode >= Mode::empty) &&
                removed == (erase ? closed : 0), "Quick start file lifecycle");
        const auto matches = mode == Mode::fail ? 6u : mode >= Mode::saved ? 8u : 0u;
        require(lookups == matches && created == (mode == Mode::saved ? 0 : matches), "Quick start search continuation");
    };
    for (auto mode : {Mode::absent, Mode::openFailure, Mode::empty, Mode::noMatch, Mode::saved, Mode::create, Mode::fail}) {
        test(mode, false);
        test(mode, true);
    }
    test(Mode::absent, false, 4);
    test(Mode::create, true, 15);
}

// Included in the startup checker's fixture namespace.
struct AutoCase {
    enum class Error { none, absent, open, nations, competitions, world, occupied };
    std::vector<std::string> lines;
    Error error{};
    bool cold{}, quick{}, minimal{}, reject{}, refill{}, cap{};
    Word clubs = 7;
    unsigned stop{};
};

void automaticCases() {
    using Error = AutoCase::Error;
    constexpr Word languages = order, labels = order + 0x100, person = order + 0x600;
    constexpr Word clubTable = fixture + 0x80000, file = options + 0x80;
    std::mt19937 random(seed);
    const auto run = [&](AutoCase test) {
        auto s = leagueInput(0x10341f50, random());
        s->memory.map(clubTable - 0x2000, 0x4000);
        Cpu c(*s);
        for (int slot : {-0x62d0, -0x7b80, -0x63c8, -0x7a54, -0x7b50, -0x7be8, -0x642c, -0x7448})
            c.put32(toc + slot, cell(slot));
        c.put32(toc - 0x62cc, languages);
        for (Word i = 0; i < 11; ++i) {
            c.put32(languages + 4 * i, labels + 8 * i);
            storeText(c, labels + 8 * i, "Lang" + std::to_string(i));
        }
        for (Word i = 0; i < 34; ++i) {
            storeText(c, labels + 0x100 + 8 * i, "N" + std::to_string(i + 10));
            c.put8(nations + i * 0x128 + 0x120, test.cold ? 6 : 0);
        }
        const std::pair<Word, const char*> tokens[] = {
            {0x110a, "DATABASE="}, {0x1114, "NORMAL"}, {0x111b, "MINIMUM"}, {0x1123, "MAXIMUM"},
            {0x112b, "MATCH_STATS="}, {0x1138, "SMALL"}, {0x113e, "LARGE"}, {0x1144, "FOREGROUND_LEAGUES="},
            {0x1158, "BACKGROUND_LEAGUES="}, {0x116c, "LANGUAGE="}, {0x1176, "ENABLE_MATCH_ENGINE="},
            {0x118b, "YES"}, {0x118f, "NO"}, {0x1192, "ENABLE_COMPUTER_BIDS="}, {0x11a8, "ON_HOLIDAY="},
            {0x11b4, "Test"}};
        for (const auto& [at, value] : tokens) storeText(c, pool + at, value);
        c.put32(cell(-0x7b98), test.cold ? 0 : nations);
        c.put32(cell(-0x7b50), test.clubs);
        c.put32(cell(-0x7be8), clubTable);
        c.put32(cell(-0x7a54), manager);
        c.put32(cell(-0x7b80), 0x013101ff);
        c.put8(cell(-0x7b80) + 4, 0x25);
        c.put32(preferences + 4, test.minimal ? 2 : 0);
        c.put32(person + 0x30, person + 0x100);
        if (test.error == Error::occupied) c.put32(manager + 4 + 0x2c0, person);
        DrawInput::reset(c, 0, 0, test.refill ? 0 : 128);
        if (test.cap) c.put_f64(DrawInput::factors + 0x18, 1);
        c.set(3, test.error == Error::absent ? 0 : path);
        c.set(4, test.quick ? options : 0);
        unsigned line{}, drawn{}, worlds{}, saved{}, released{}, appointed{}, exits{};
        const auto call = [&](State& state, Word target, unsigned n) -> Word {
            Cpu cpu(state);
            if (n == 1) line = drawn = 0;
            const auto a = cpu.r(3), b = cpu.r(4);
            switch (target) {
            case 0x10746280: return path;
            case 0x1077dbf0:
                storeText(cpu, a, readText(cpu, b));
                return a;
            case 0x10739de0: return test.error == Error::open ? 0 : file;
            case 0x10746f80:
                require(a == file && line <= test.lines.size(), "Auto setup file position");
                if (line == test.lines.size()) return 0x100;
                storeText(cpu, b, test.lines[line++]);
                return 0x180;
            case 0x10745fc0: return a;
            case 0x107394e0:
            case 0x1077dcd0: return readText(cpu, a).compare(0, cpu.r(5), readText(cpu, b));
            case 0x1077dda0: {
                const auto match = readText(cpu, a).find(readText(cpu, b));
                return match == std::string::npos ? 0 : a + match;
            }
            case 0x1077dbd0: return readText(cpu, a).size();
            case 0x107766f0: return Word(-1);
            case 0x1009ef90:
                require(test.cold && b == 1, "Auto setup reload");
                cpu.put32(cell(-0x7b98), nations);
                return test.error != Error::nations;
            case 0x10190180:
                for (Word i = 0; i < 34; ++i)
                    require(!cpu.u8(nations + i * 0x128 + 0x120), "Old automatic league");
                return test.error != Error::competitions;
            case 0x100d4ee0: return labels + 0x100 + 8 * ((a - nations) / 0x128);
            case 0x103559a0: return readText(cpu, b) == "ALL";
            case 0x10726da0: return a != 1;
            case 0x100b8b80: return a != 2;
            case 0x1013fb60:
            case 0x1013feb0:
            case 0x1013f680:
                require(a == preferences, "Auto setup preferences");
                if (target == 0x1013f680 && b < 8) cpu.put32(a + 4, b);
                return 0;
            case 0x10739890:
            case 0x10768810:
            case 0x1077b720:
            case 0x10769b60: return 0;
            case 0x1076f7d0:
                ++exits;
                require(a == Word(-1), "Auto setup failure exit");
                return 0; // Continue through the error report in the isolated model.
            case 0x10343630:
                ++worlds;
                require(a == test.quick && cpu.u8(cell(-0x743c)) && cpu.u8(cell(-0x62d0)), "Auto setup world flags");
                return test.error == Error::world ? 0x100 : 0x101;
            case 0x10739b40:
                require(cpu.r(6) == options && cpu.r(7) == pool + 0x13d, "Quick start file name");
                return 0;
            case 0x1034ba30:
                require(b == 23, "Auto setup version");
                ++saved;
                return 0;
            case 0x1034dea0:
                require(a == 1 && saved == released + 1, "Auto setup cleanup order");
                ++released;
                return 0;
            case 0x103554f0: return person;
            case 0x107158a0:
                require(a == person + 0x34 && b == 1 && !cpu.r(5) && cpu.r(6) == 1966, "Auto setup birth date");
                return 0;
            case 0x10145fd0:
                require(a == manager && b == person && cpu.u16(person + 0x5c) == 1966, "Auto setup human");
                return 0;
            case 0x10147fd0: return 0;
            case 0x1077b770: return 0xfeed0002;
            case 0x10342c80: return test.cap ? 50 : 3;
            case 0x100c7d00:
                require(++drawn <= 5, "Unbounded fixture draw");
                if (drawn == 1 && (test.clubs > 7 || test.reject)) {
                    if (test.clubs > 7) cpu.put32(cell(-0x7b50), 0);
                    return 1;
                }
                cpu.put32(a + 0x2c, test.reject && drawn == 2 ? 0 : test.reject && drawn == 3 ? nations + 0x128 : nations);
                return 0;
            case 0x100d3c40: return !test.reject || drawn == 5;
            case 0x100c4400: return labels;
            case 0x100c4cf0: return labels + 8;
            case 0x103414d0:
                require(a == person && cpu.u32(a + 12) == nations && cpu.u32(a + 0x2c) == labels + 8, "Automatic club");
                ++appointed;
                return 0;
            default: throw std::runtime_error("Unexpected automatic service " + hex_address(target));
            }
        };
        check_return(suite, *s, setup_start::runAutoSetup, call, test.stop);
        if (test.stop) return;
        require(worlds == saved + appointed + 2 * (test.error == Error::occupied) && saved == released &&
                    exits == 2 * (test.error == Error::nations || test.error == Error::competitions || test.error == Error::world),
                "Automatic setup lifecycle");
    };
    const std::string fg = "FOREGROUND_LEAGUES=", bg = "BACKGROUND_LEAGUES=";
    const std::vector<std::string> ready{fg + "N10"};
    run({{}, Error::absent});
    run({{}, Error::open});
    run({{}});
    run({{"OTHER", "A  B", "DATABASE= NORMAL", "DATABASE=MINIMUM", "DATABASE=MAXIMUM", "DATABASE=NONE",
          "MATCH_STATS=NORMAL", "MATCH_STATS=SMALL", "MATCH_STATS=LARGE", "MATCH_STATS=BAD",
          "LANGUAGE=Lang0", "LANGUAGE=Lang3", "LANGUAGE=Lang2", "ENABLE_MATCH_ENGINE=NO",
          "ENABLE_MATCH_ENGINE=YES", "ENABLE_MATCH_ENGINE=", "ENABLE_COMPUTER_BIDS=NO",
          "ENABLE_COMPUTER_BIDS=YES", "ENABLE_COMPUTER_BIDS=", "ON_HOLIDAY=YES", "ON_HOLIDAY=NO", "ON_HOLIDAY="}});
    run({{bg + "N11"}});
    run({{fg + "?,N11"}});
    run({.lines = {fg + "N10,N11", bg + "N10"}, .minimal = true});
    for (auto error : {Error::none, Error::nations, Error::competitions}) {
        run({{"LANGUAGE=Lang2", fg + "ALL", bg + "ALL"}, error, true, true});
        run({{bg + "ALL", fg + "ALL"}, error, true, true, true});
    }
    run({.lines = {bg + "N10", fg + "N10", bg + "N10"}, .quick = true});
    run({.lines = {fg + "N10", fg + "N10", bg + "N11", bg + "N11"}, .quick = true});
    run({.lines = {"DATABASE=MINIMUM", bg + "N10", "DATABASE=NORMAL", fg + "N10"}, .quick = true});
    run({.lines = {"DATABASE=MINIMUM", fg + "N10", "DATABASE=MAXIMUM", bg + "N10"}});
    run({ready, Error::world, false, true});
    run({ready, Error::occupied});
    run({.lines = {"ON_HOLIDAY=YES", fg + "N10"}, .reject = true});
    for (Word clubs : {0u, 7u, Word(-7), 65535u, 65536u, 0xffff0000u, 0x80000000u})
        for (bool refill : {false, true}) run({.lines = ready, .refill = refill, .clubs = clubs});
    run({.lines = ready, .cap = true, .clubs = 65536});
    run({.lines = ready, .stop = 2});
    run({.lines = ready, .stop = 20});
}

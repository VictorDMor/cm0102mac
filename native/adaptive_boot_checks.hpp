// Reenter the setup loop in a temporary start-screen world. The input
// boundary stands in for the player and can ask for another attempt.
struct BootInput {
    static inline BootInput* active{};
    decltype(dispatch_probe) previous = dispatch_probe;
    unsigned attempts{}, cleanups{}, requests{}, retries{};
    bool preferences{};
    std::vector<std::vector<std::uint8_t>> observations;
    BootInput(unsigned repeats, bool request) : retries(repeats), preferences(request) {
        require(!previous && !active, "Another startup fixture is active");
        active = this;
        dispatch_probe = answer;
    }
    ~BootInput() { active = nullptr; dispatch_probe = previous; }
    static bool answer(State& s) {
        guest::Cpu c(s);
        auto& test = *active;
        switch (s.pc) {
        case 0x102d5b30:
            require(c.r(3) == (test.requests++ ? 0x400u : 0x80u) && !c.r(4), "Game service setup");
            break;
        case 0x1073c730: {
            const auto manager = c.toc(-0x7bb0);
            const auto history = c.u32(manager + 0x10);
            require(c.r(3) == manager && c.u32(c.u32(history)) == 0x10334550 &&
                    c.u32(c.u32(history + 8)) == 0x10334940 && c.u32(history + 0x14) == test.preferences, "Startup menu contents");
            for (int key : {-0x743c, -0x62ac, -0x62b0, -0x63d0, -0x63cc})
                require(!c.u8(c.toc(key)), "Stale flags on startup retry");
            test.observations.push_back(s.memory.copy_out(history, 0x110));
            test.observations.push_back(random_state(s));
            if (test.attempts++ < test.retries) {
                c.put8(c.toc(test.attempts == 1 ? -0x63cc : -0x63d0), 1);
                c.put8(c.toc(-0x743c), 1);
                c.put8(c.toc(-0x62b0), 1);
                c.put8(c.toc(-0x62ac), 1);
            }
            break;
        }
        case 0x1034dea0:
            require(c.r(3) == 1 && (c.u8(c.toc(-0x63cc)) || c.u8(c.toc(-0x63d0))), "Startup cleanup");
            ++test.cleanups;
            break;
        case 0x1076f7d0: throw std::runtime_error("Unexpected exit in boot fixture");
        default: return false;
        }
        c.set(3, 0);
        c.finish();
        return true;
    }
};
inline void compare_boot(const char* path) {
    const auto run = [&](bool original, std::string_view seed, bool preferences, unsigned retries, unsigned expected,
                         bool later) {
        Temporary temp;
        Clock clock;
        clock.idle_input = true;
        if (later) clock.seconds += 10;
        const auto state = std::make_unique<State>();
        auto& s = *state;
        load_match_snapshot(s, path);

        guest::Cpu c(s);
        c.set(2, c.u32(c.sp() + 0x14));
        const auto manager = c.toc(-0x7bb0);
        c.put16(manager + 0x2c58, 0);
        s.platform = std::make_shared<NativePlatform>(temp.path / "game", temp.path / "user",
                                                      AudioMode::offline, EventMode::isolated);
        auto& routes = setup_start_diagnostics(s);
        routes.original = original;
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        const auto options = c.toc(-0x7410);
        std::string text;
        if (!seed.empty()) text = "-seed " + std::string(seed);
        const bool offline = seed == "bad" || seed == "8123";
        if (offline) text += " -nonetwork";
        for (unsigned i = 0; i <= text.size(); ++i) c.put8(options + i, text[i]);
        c.put8(c.r(2) - 0x38b8, 1);
        c.put8(c.u32(c.toc(-0x7ac8)) + 0x12b, !preferences);
        c.put8(c.toc(-0x745c), 0);
        BootInput fixture(retries, preferences);
        s.code_fragment_observer = &clock;
        s.budget = s.executed + 50000000;
        try { c.call(0x103342b0, return_sentinel); }
        catch (const std::exception& e) {
            throw std::runtime_error("Boot " + hex_address(s.pc) + " " + hex_address(c.lr()) + " " + e.what());
        }
        const auto initial = c.u32(c.toc(-0x7450));
        require(initial == expected && c.u8(c.r(2) - 0x38b8) == !offline, "Startup options");
        require(!c.u16(c.toc(-0x7b80)) && c.u16(c.toc(-0x7b80) + 2) == 2001, "Initial date");
        require(c.u32(manager + 0x2c00) == c.toc(-0x4e20) && c.u32(manager + 0x2c04) == c.toc(-0x4e24) &&
                c.u32(manager + 0x2c14) == c.toc(-0x4e28) && c.u16(manager + 0x2c18) == 5, "Default manager list");
        require(c.r(3) == 1 && fixture.requests == 2 && fixture.attempts == retries + 1 && fixture.cleanups == retries &&
                c.u8(c.toc(-0x745c)) == 1, "Startup completion");
        for (auto entry : {0x103342b0, 0x103344c0}) {
            const auto index = setup_start::Index::find(entry);
            require(counts[index] - before[index] == (entry == 0x103342b0 ? 1 : retries + 1), "Startup entry route");
        }
        fixture.observations.push_back(s.memory.copy_out(c.toc(-0x7b80), 8));
        fixture.observations.push_back(s.memory.copy_out(c.toc(-0x7450), 4));
        fixture.observations.push_back(s.memory.copy_out(manager + 0x2c00, 26));
        fixture.observations.push_back(random_state(s));
        std::array<unsigned, 8> draws{};
        for (auto& draw : draws) {
            c.call(0x1077b770, return_sentinel);
            draw = c.r(3);
        }
        return std::pair{std::move(fixture.observations), draws};
    };
    const auto check = [&](std::string_view seed, bool request, unsigned retries, unsigned expected, bool later = false) {
        const auto reference = run(true, seed, request, retries, expected, later);
        const auto actual = run(false, seed, request, retries, expected, later);
        require(actual == reference, "Boot seed, RNG, history or defaults changed");
        return actual.second;
    };
    // Zero is stored literally, but initializes the same time-based
    // stream as an omitted or malformed option. Positive seeds survive
    // both elapsed time and failed attempts without being reset.
    const auto absent = check("", true, 0, 1000000);
    const auto invalid = check("bad", false, 0, 1000000);
    const auto zero = check("0", false, 0, 0);
    const auto explicitSeed = check("8123", false, 0, 8123);
    const auto repeated = check("8123", true, 2, 8123, true);
    const auto delayed = check("0", true, 0, 0, true);
    const auto negative = check("-7", false, 0, unsigned(-7));
    require(absent == invalid && invalid == zero && explicitSeed == repeated &&
            explicitSeed != absent && negative != explicitSeed && delayed != zero, "Startup random sequence");
    std::cout << "Startup loop matched for five seed inputs and two consecutive retries\n";
}

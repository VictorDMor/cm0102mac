// Dispatch the manager group callbacks encoded in the setup TOC on
// disposable worlds. Synthetic input only, with no actual file load.
inline void compare_manager_assignment(const char* path, const std::filesystem::path& temp) {
    enum class Case { automatic, away, host, locked, lockedAway, two, editing, inGame, onHoliday };
    const auto run = [&](bool original, Case test) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        const auto open = c.u32(c.toc(-0x63d4)), close = c.u32(c.toc(-0x63d8));
        require(open == 0x103551f0 && close == 0x10355450, "Manager group callbacks");
        const unsigned entries[] = {0x10354eb0, open, close, 0x103557e0};
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        const auto humans = c.u32(c.toc(-0x7a54));
        const auto stored = t.invoke(0x10148eb0, {humans, t.instance});
        require(stored && c.u8(t.instance + 0x6b) == 1, "Initial manager");
        const auto human = stored - 0x9a01;
        const bool away = test == Case::away || test == Case::lockedAway;
        const bool locked = test == Case::locked || test == Case::lockedAway;
        const bool host = test == Case::host;
        const bool two = test == Case::two;
        const bool inGame = test == Case::inGame;
        const bool editing = test == Case::editing || inGame;
        const bool onHoliday = test == Case::onHoliday;
        const auto slot = t.manager + 4;
        c.put8(c.toc(-0x745c), inGame);
        c.put8(c.toc(-0x62b0), host);
        c.put8(c.toc(-0x62ac), 0);
        for (unsigned i = 0; i < 100; ++i) c.put8(stored + i, 0);
        if (locked) c.put16(stored, 0x4100);
        c.put8(human + 0x9984, away);
        c.put8(human + 0x9a65, onHoliday);
        c.put32(humans + 8, onHoliday);
        c.put32(humans + 12, away);
        c.put32(slot, 0);
        unsigned second = 0;
        std::vector<std::vector<std::uint8_t>> pages;
        const auto capture = [&] {
            pages.push_back(t.records({{t.instance, 0x70}, {second, 0x70}, {human + 0x9984, 0xe2}, {humans, 16},
                                       {t.manager, 0x58}, {t.manager + 0x2c38, 0x30}, {t.manager + 0x2581a0, 24}}));
        };
        if (editing || two) {
            t.invoke(open, {0});
            second = c.u32(slot);
            require(second && second != t.instance && t.builder() == 0x10339b80 &&
                    t.invoke(0x103557e0, {}) == 1, "New manager reservation");
            capture();
            if (two) {
                c.put8(second + 0x6b, 1);
                const auto key = t.invoke(0x10148eb0, {humans, second});
                require(key && key != stored, "Second manager record");
                c.put8(key, 0);
                c.put32(slot, 0);
            }
        }
        if (editing) {
            t.invoke(close, {});
            require(!c.u8(second + 0x6b) && !t.invoke(0x103557e0, {}) && !c.u32(humans + 12),
                    "Abandoned reservation");
        } else {
            const auto prompt = t.invoke(0x10354eb0, {});
            const bool holiday = host || test == Case::locked || onHoliday;
            require(prompt == (host || locked || onHoliday) && c.u8(human + 0x9a65) == holiday && c.u32(humans + 8) == holiday &&
                    c.u8(human + 0x9984) == away && c.u32(humans + 12) == away, "Manager restore flags");
            require(!t.invoke(0x103557e0, {}), "Confirmed manager counted as editing");
            if (prompt) {
                require(c.u32(slot) == (onHoliday ? t.instance : 0), "Protected or holiday manager assignment");
                t.invoke(open, {0});
                require(t.builder() == 0x10338b40, "Expected manager list");
                t.rebuild({800, 600});
                const auto resume = t.find(24);
                require(resume >= 0 && c.u32(t.control(resume) + 0x48) == t.instance, "Missing manager link");
                pages.push_back(t.meanings());
            } else {
                require(c.u32(slot) == std::max(t.instance, second) &&
                        c.u32(t.manager + 0x2581b0) == c.toc(-0x63d4) &&
                        c.u32(t.manager + 0x2581b4) == c.toc(-0x63d8), "Direct manager assignment");
                if (two) require(c.u32(slot + 0x2c) == std::min(t.instance, second), "Queued manager assignment");
                capture();
                if (!two) {
                    if (away) {
                        require(t.invoke(0x10147e70, {humans, 0}) == 1, "Away state after direct assignment");
                        t.invoke(0x10338a90, {});
                        t.rebuild({800, 600});
                        const auto club = t.find(2005);
                        require(t.value(4) == 1 && t.find(24) < 0 && t.find(25) >= 0 && club >= 0 &&
                                c.u32(t.control(club) + 0x48) == t.managed, "Assigned manager row");
                        pages.push_back(t.meanings());
                        capture();
                    }
                    t.invoke(close, {});
                    t.invoke(close, {});
                    require(c.u8(t.instance + 0x6b) == 1 && c.u8(human + 0x9984) && c.u32(humans + 12) == 1,
                            "Group close lost a manager or counted the same absence twice");
                }
            }
        }
        capture();
        const bool prompt = host || locked || onHoliday;
        const unsigned expected[] = {!editing, editing || two || prompt,
                                     editing ? 1u : two || prompt ? 0u : 2u,
                                     test == Case::automatic ? 1u : 2u};
        for (unsigned i = 0; i < std::size(entries); ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] - before[index] == expected[i], "Manager assignment route");
        }
        return pages;
    };
    for (auto test : {Case::automatic, Case::away, Case::host, Case::locked, Case::lockedAway,
                      Case::two, Case::editing, Case::inGame, Case::onHoliday}) {
        const auto original = run(true, test);
        require(run(false, test) == original, "Manager assignment, callback records or RNG changed");
    }
    std::cout << "Manager assignment matched for protected, automatic, queued and abandoned slots\n";
}

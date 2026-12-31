// Compare the ranking and the menu in disposable copies. The reference
// world already has records. Reset every bucket for the synthetic cases.
std::vector<std::uint8_t> hall_of_fame_table(TransferScene& t) {
    return t.s.memory.copy_out(t.c.u32(t.c.toc(-0x7414)), 324000);
}
void hall_of_fame_rows(TransferScene& t, unsigned count) {
    auto& c = t.c;
    const auto table = c.u32(c.toc(-0x7414));
    t.s.memory.copy_in(table, std::vector<std::uint8_t>(324000));
    for (unsigned category = 0; category < 27; ++category)
        for (unsigned k = 0; k < count; ++k) {
            // A record is 0x78 bytes: the manager's name, the club's name from +0x32, a date and the score at +0x68.
            const auto row = table + category * 12000 + k * 0x78;
            const std::string manager = "Manager Number " + std::to_string(k + 1) + (k % 3 == 0 ? " With A Long Name" : ""),
                              club = "Club of " + std::to_string(k + 1);
            for (unsigned i = 0; i <= manager.size(); ++i) c.put8(row + i, i < manager.size() ? manager[i] : 0);
            for (unsigned i = 0; i <= club.size(); ++i) c.put8(row + 0x32 + i, i < club.size() ? club[i] : 0);
            c.put32(row + 0x64, 11300 + k * 40); c.put32(row + 0x68, 1000 - k * 7);
        }
}
inline void compare_fame(const char* path, const std::filesystem::path& temp) {
    constexpr unsigned entries[] = {0x1033fc60, 0x1033fcf0, 0x103408d0};
    auto run = [&](bool original, unsigned rows) {
        TransferScene t(path, temp);
        auto& c = t.c;
        const bool inGame = rows == 20 || rows == 100;
        c.put8(c.toc(-0x745c), inGame);
        c.put8(t.manager + 0x2c5f, 0);
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        hall_of_fame_rows(t, rows);
        const auto table = hall_of_fame_table(t);
        t.invoke(entries[0], {});
        require(t.builder() == entries[1] && c.u32(c.u32(t.history() + 8)) == entries[2] &&
                !t.value(0) && !t.value(1) && !t.value(2), "Hall of Fame opener");
        std::vector<std::vector<std::uint8_t>> pages;
        const unsigned last = rows == 7 ? 26 : 2;
        for (unsigned page = 0; page <= last; ++page) {
            t.rebuild({800, 600});
            const auto grid = t.value(2);
            const unsigned current = rows == 7 ? page : page * 13;
            require(t.value(0) == current && grid < t.grids(), "Hall of Fame selection or panel");
            if (page && rows == 100)
                require(t.value(1) == 17 && t.invoke(0x10743510, {t.manager, grid}) == 17, "Fame scroll position");
            require(t.find(47) >= 0 && (t.find(48) < 0) == inGame, "Hall of Fame file actions");
            pages.push_back(t.meanings());
            pages.push_back(t.records({{t.grid(grid), 0x20}}));
            std::array<bool, 27> choices{};
            const auto next = rows == 7 ? page + 1 : (page + 1) * 13;
            int pick = -1;
            for (unsigned i = 0; i < t.controls(); ++i) {
                const auto control = t.control(i);
                if (c.u32(control + 8) != 46) continue;
                const auto id = c.u32(control + 0x48);
                require(id < choices.size() && !choices[id] && id != current, "Hall of Fame category menu");
                choices[id] = true;
                if (id == next) pick = int(i);
            }
            require(std::count(choices.begin(), choices.end(), true) == 26, "Hall of Fame available categories");
            if (page == last) break;
            if (rows == 100 && !page) {
                t.invoke(0x107145f0, {t.grid(grid), 17});
                t.invoke(0x10714630, {t.grid(grid)});
                t.invoke(0x10714110, {t.grid(grid), 0});
            }
            const auto old = t.invoke(0x10743510, {t.manager, grid});
            require(pick >= 0 && t.invoke(entries[2], {unsigned(pick)}) == unsigned(-11) && t.value(0) == next &&
                    t.value(1) == old, "Hall of Fame category change");
        }
        require(hall_of_fame_table(t) == table, "Hall of Fame browsing changed the rankings");
        const unsigned action = inGame ? 47 : 48;
        const auto option = t.find(action);
        require(option >= 0 && t.invoke(entries[2], {unsigned(option)}) == unsigned(-4) && t.builder() == 0x100ee220 &&
                t.value(2) == unsigned(inGame) && t.value(12) == action - 7, "Hall of Fame file browser");
        pages.push_back(t.records({{t.value(7), 31}}));
        const unsigned expected[] = {1, last + 1, last + 1};
        for (unsigned i = 0; i < std::size(entries); ++i) {
            const auto slot = setup_start::Index::find(entries[i]);
            require(counts[slot] - before[slot] == expected[i], "Hall of Fame menu route");
        }
        return pages;
    };
    for (unsigned rows : {0u, 7u, 20u, 21u, 100u}) {
        const auto original = run(true, rows);
        require(run(false, rows) == original, "Hall of Fame menu, history, table or RNG changed");
    }
    // Resolve the path again after each write. The platform places
    // new files on the writable volume and reads them back from there.
    const auto files = [&](bool original) {
        Temporary sandbox;
        TransferScene t(path, sandbox.path);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        c.put8(c.toc(-0x745c), 0);
        c.put8(c.toc(-0x7bac), 1);
        const auto table = c.u32(c.toc(-0x7414));
        hall_of_fame_rows(t, 2);
        const auto ranking = hall_of_fame_table(t);
        t.invoke(entries[0], {});
        t.rebuild({800, 600});
        const auto source = c.toc(-0x54cc);
        const auto stored = t.invoke(0x10746280, {source + 0x39, source + 0x43});
        std::string binary;
        for (unsigned i = 0; i < 255 && c.u8(stored + i); ++i) binary += char(c.u8(stored + i));
        const std::string report = ":FameTest.txt";
        const auto host = [&](const std::string& name) {
            auto result = t.s.platform->guest_file_path(name);
            const auto root = std::filesystem::canonical(sandbox.path).string() + "/";
            require(result && std::filesystem::weakly_canonical(*result).string().starts_with(root),
                    "Hall of Fame temporary file");
            std::filesystem::create_directories(result->parent_path());
            return *result;
        };
        const auto read = [&](const auto& file) {
            std::ifstream input(file, std::ios::binary);
            require(bool(input), "Expected temporary Hall of Fame file");
            return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(input), {});
        };
        host(report);
        host(binary);
        require(t.invoke(0x10141990, {table}) == 1, "Temporary ranking binary");
        std::vector<std::vector<std::uint8_t>> outputs{read(host(binary))};
        const auto process = [&](unsigned action, const std::string& name) {
            const auto buffer = t.invoke(0x107735f0, {256});
            require(buffer && name.size() < 256, "Hall of Fame temporary name");
            for (unsigned i = 0; i <= name.size(); ++i) c.put8(buffer + i, name[i]);
            c.put32(t.manager + 0x2581a0, action);
            c.put32(t.manager + 0x2581a4, buffer);
            c.put8(t.manager + 0x2c5f, 1);
            c.put16(t.manager + 0x25819e, 0);
            const auto result = t.invoke(entries[2], {unsigned(-1)});
            require(!result && !c.u32(t.manager + 0x2581a0) && !c.u32(t.manager + 0x2581a4) &&
                    c.u8(c.toc(-0x7bac)), "Hall of Fame file callback");
            outputs.push_back(t.records({{t.manager + 0x25819e, 12}}));
            require(hall_of_fame_table(t) == ranking, "Hall of Fame rankings after file action");
        };
        process(40, report);
        outputs.push_back(read(host(report)));
        const std::string text(outputs.back().begin(), outputs.back().end());
        require(text.contains("Manager Number 1") && text.contains("Club of 2"), "Hall of Fame text report");
        t.s.memory.copy_in(table, std::vector<std::uint8_t>(324000));
        process(41, binary);
        outputs.push_back(read(host(binary)));
        require(c.u32(table + 0x68) == 1000 && outputs.front().size() == 324012 &&
                outputs.back().size() == 324012, "Hall of Fame binary round trip");
        constexpr unsigned expected[] = {1, 1, 2};
        for (unsigned i = 0; i < std::size(entries); ++i) {
            const auto slot = setup_start::Index::find(entries[i]);
            require(counts[slot] - before[slot] == expected[i], "Hall of Fame file route");
        }
        return outputs;
    };
    const auto baseline = files(true);
    require(files(false) == baseline, "Hall of Fame file result changed");
    std::cout << "Hall of Fame matched for 27 categories and 0, 7, 20, 21 and 100 managers\n";
}

void hall_of_fame_builder(const char* path) {
    Temporary temp;
    compare_fame(path, temp.path);
    paged_screen_fixture(path, "Hall of Fame", 0x1033fcf0, ScreenRect{110, 170, 780, 535}, false, {
        {"reference", [](TransferScene& t) { t.invoke(0x1033fc60, {}); }},
        {"empty", [](TransferScene& t) { hall_of_fame_rows(t, 0); t.invoke(0x1033fc60, {}); }},
        {"twenty managers", [](TransferScene& t) { hall_of_fame_rows(t, 20); t.invoke(0x1033fc60, {}); }},
        {"seven managers", [](TransferScene& t) { hall_of_fame_rows(t, 7); t.invoke(0x1033fc60, {}); }},
    }, [](TransferScene& t) {
        const auto instance = t.c.u32(t.manager + 4); t.c.put32(t.manager + 4, 0);
        require(!adaptive_screen_available(t.s, 0x1033fcf0), "Hall of Fame gate accepted a missing instance");
        t.c.put32(t.manager + 4, instance);
    }, hall_of_fame_table);
}

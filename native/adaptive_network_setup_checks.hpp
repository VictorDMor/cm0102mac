// Pre-populate the session and its discovery replies. Do not start a
// transport, request discovery, join a server or open a saved game.
inline void compare_network_setup(const char* path, const std::filesystem::path& temp) {
    const auto run = [&](bool original, unsigned choice, unsigned servers) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        constexpr unsigned entries[] = {0x10337850, 0x10337890, 0x103379f0, 0x10337c00, 0x10337ca0,
                                        0x10337e20, 0x10338300, 0x10338370, 0x10338750, 0x10354fe0};
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        std::vector<std::vector<std::uint8_t>> pages;
        const auto name = c.toc(-0x4e1c);
        const auto address = t.manager + 0x2c64;
        const auto session = allocate(t.s, 0xc39b0, true);
        const auto counter = session + 0xc35c4;
        const auto build = [&] {
            t.rebuild({800, 600});
            pages.push_back(t.meanings());
            pages.push_back(t.records({{name, 50}, {counter, 502}, {t.manager + 0x2c58, 16}}));
        };
        require(!c.u32(address), "Network setup requires an offline fixture");
        t.invoke(0x10337850, {});
        require(t.builder() == 0x10337890, "Network menu opener");
        build();
        for (unsigned i = 16; i <= 19; ++i) require(t.find(i) >= 0, "Missing network menu action");
        c.put16(name, 0x4100);
        require(t.invoke(0x103379f0, {unsigned(t.find(choice))}) == unsigned(-4) && !c.u8(name),
                "Network menu command");
        c.put32(address, session);
        if (choice != 19) {
            require(t.builder() == 0x10337ca0 && t.value(0) == (choice != 16) && t.value(1) == (choice == 17),
                    "Host type");
            build();
            const int editor = t.find(20);
            require(editor >= 0 && !c.u8(c.toc(-0x62ac)) && !c.u8(c.toc(-0x62b0)), "Host form");
            c.put16(name, 0x4200);
            require(t.invoke(0x10337e20, {unsigned(editor)}) == unsigned(-11), "Edit host name");
            build();
            require(t.find(unsigned(-3)) >= 0, "Missing host command");
        } else {
            require(t.builder() == 0x10338370 && !t.value(0), "Join opener");
            c.put16(counter, servers);
            for (unsigned i = 0; i < servers; ++i) c.put16(counter + 2 + i * 50, (0x41 + i) << 8);
            build();
            const auto editor = t.find(22);
            require(editor >= 0 && t.find(21) >= 0 && t.value(0) == servers, "Server list count or controls");
            const auto stale = servers ? t.find(23) : editor;
            require(stale >= 0, "Missing stale game control");
            c.put16(counter, servers + 1);
            require(t.invoke(0x10338750, {unsigned(stale)}) == unsigned(-11) && !c.u8(name), "Stale game list");
            c.put16(counter, servers);
            unsigned found = 0;
            for (unsigned i = 0; i < t.controls(); ++i) {
                if (c.u32(t.control(i) + 8) != 23) continue;
                require(t.invoke(0x10338750, {i}) == unsigned(-11) && c.u16(name) == (0x41u + found) << 8,
                        "Game name selection");
                ++found;
            }
            require(found == servers, "Selectable game rows");
            if (!servers) {
                c.put16(name, 0x4300);
                require(t.invoke(0x10338750, {unsigned(editor)}) == unsigned(-11), "Game name edit");
            }
            build();
            require(t.find(unsigned(-3)) >= 0, "Missing join command");
        }
        c.put32(address, 0);
        const bool lost = choice == 16 || (choice == 19 && !servers);
        if (lost) {
            // No loaded database or transport. The capture does not
            // include the OS cursor handles used by progress updates.
            c.put32(c.toc(-0x7b5c), 0);
            c.put8(c.toc(-0x5b14), 0);
            const auto result = choice == 16 ? t.invoke(0x10354fe0, {0, name}) :
                                               t.invoke(0x10338750, {unsigned(t.find(unsigned(-3)))});
            require(result == unsigned(-4) && !c.u32(address) && t.builder() == 0x100f08c0 &&
                    c.u8(t.manager + 0x2c5e) == (choice == 16), "Lost session warning");
            build();
        }
        const bool host = choice != 19;
        const auto selections = servers ? servers + 1 : 3;
        const unsigned expected[] = {1, 1, 1, host, host ? 2u : 0u, host, !host, host ? 0u : 2u,
                                     host ? 0u : selections, lost};
        for (unsigned i = 0; i < std::size(entries); ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + expected[i], "Network setup route count");
        }
        return pages;
    };
    for (unsigned choice : {16u, 17u, 18u, 19u}) {
        for (unsigned servers : {0u, 3u, 7u, 10u}) {
            if (choice != 19 && servers) continue;
            const auto original = run(true, choice, servers);
            require(run(false, choice, servers) == original, "Network setup controls, records or RNG changed");
        }
    }
    std::cout << "Network setup matched for all four choices and lists of 0, 3, 7 and 10 games\n";
}

inline void compare_setup_archive(const char* path) {
    constexpr unsigned saved = 0x10355820, quick = 0x103558e0, write = 0x10355d60, read = 0x10355f70;
    auto run = [&](bool original, unsigned flag, unsigned years) {
        Temporary sandbox;
        TransferScene t(path, sandbox.path);
        auto& c = t.c;
        zipdir_diagnostics(t.s).original = original;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : {saved, quick, write, read}) routes.entry_original[setup_start::Index::find(pc)] = original;
        const auto enabled = c.toc(-0x7a68), duration = c.toc(-0x7990), running = c.toc(-0x7bac);
        const std::string name = ":SettingsTest.sav";
        const auto buffer = t.invoke(0x107735f0, {256});
        require(buffer && name.size() < 256, "Settings temporary file path");
        for (unsigned i = 0; i <= name.size(); ++i) c.put8(buffer + i, name[i]);
        const auto host = [&] {
            auto result = t.s.platform->guest_file_path(name);
            const auto root = std::filesystem::canonical(sandbox.path).string() + "/";
            require(result && std::filesystem::weakly_canonical(*result).string().starts_with(root),
                    "Settings temporary volume");
            std::filesystem::create_directories(result->parent_path());
            return *result;
        };
        host();
        c.put8(running, 1);
        auto check = [&](unsigned saveResult, unsigned quickResult) {
            auto a = t.invoke(saved, {buffer}), b = t.invoke(quick, {buffer});
            require(a == saveResult && b == quickResult && c.u8(running) == 1, "Archive type filters");
        };
        require(c.u32(c.toc(-0x63c4)) == saved && c.u32(c.toc(-0x4e38)) == quick, "File browser descriptors");
        check(2, 2);
        c.put8(enabled, flag);
        c.put8(duration, years);
        t.invoke(write, {buffer});
        require(c.u8(running) == 1 && c.u8(enabled) == flag && c.u8(duration) == years, "Settings write");
        const auto file = host();
        std::ifstream input(file, std::ios::binary);
        require(bool(input), "Settings file missing");
        std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(input), {});
        input.close();
        constexpr std::string_view member = "fifa_transfer_rules.zip";
        constexpr unsigned payload = 264008;
        const auto word = [&](unsigned offset) {
            return (unsigned(bytes.at(offset)) << 24) | (bytes.at(offset + 1) << 16) |
                   (bytes.at(offset + 2) << 8) | bytes.at(offset + 3);
        };
        require(bytes.size() == payload + 2 && bytes[0] == 4 && bytes[1] == 22 && word(4) == 1 &&
                word(8) == payload && word(12) == 2 && std::equal(member.begin(), member.end(), bytes.begin() + 16) &&
                !bytes[16 + member.size()] && bytes[payload] == (flag == 0xff ? 0x82 : flag) &&
                bytes[payload + 1] == years, "FIFA settings directory and compressed bytes");
        check(1, 2);
        c.put8(enabled, 0xac);
        c.put8(duration, 0xbd);
        t.invoke(read, {buffer});
        require(c.u8(running) == 1 && c.u8(enabled) == flag && c.u8(duration) == (flag == 1 ? 5 : years), "Settings read");
        auto setType = [&](unsigned format, unsigned kind) {
            std::fstream out(file, std::ios::binary | std::ios::in | std::ios::out);
            out.put(char(format)).put(char(kind)); out.close();
            require(bool(out), "Updating temporary file format");
        };
        if (flag < 0xff) {
            std::filesystem::resize_file(file, 264009);
            c.put8(enabled, 0xac);
            c.put8(duration, 0xbd);
            t.invoke(read, {buffer});
            // At EOF the compressed reader reuses the first byte. The
            // settings reader still sees a successful second transfer.
            require(c.u8(enabled) == flag && c.u8(duration) == (flag == 1 ? 5 : flag) && c.u8(running) == 1,
                    "Truncated settings member");
        }
        // Only the signature varies. Formats 1 and 2 have legacy directories.
        setType(4, 23);
        check(2, 1);
        setType(3, 22);
        check(1, 2);
        setType(4, 21);
        check(2, 2);
        setType(2, 22);
        check(1, 2);
        setType(1, 23);
        check(2, 1);
        setType(5, 22);
        check(2, 2);
        setType(4, 22);
        std::filesystem::resize_file(file, 8);
        check(1, 2);
        const unsigned reads = flag < 0xff ? 2 : 1;
        const auto& zip = zipdir_diagnostics(t.s);
        const auto reached = [&](unsigned entry, unsigned n) {
            const auto slot = zipdir::Index::find(entry);
            return zip.original_calls[slot] == (original ? n : 0) && zip.returns[slot] == (original ? 0 : n);
        };
        require(reached(0x107481d0, 18) && reached(0x107475b0, 1 + reads) && reached(0x10747cc0, 2) &&
                reached(0x10747a80, 2 * reads) && reached(0x10747900, 1 + reads), "Archive service routes");
        for (auto pc : {saved, quick, write, read}) {
            const auto slot = setup_start::Index::find(pc);
            require(counts[slot] - before[slot] == (pc == saved || pc == quick ? 9 : pc == read ? reads : 1), "Settings file route");
        }
        return std::pair{bytes, t.records({{enabled, 1}, {duration, 1}, {running, 1}})};
    };
    for (unsigned flag : {0u, 1u, 2u, 0xffu}) {
        const unsigned duration = flag == 0xff ? 0xff : 9;
        const auto reference = run(true, flag, duration);
        require(run(false, flag, duration) == reference, "Settings file, flags or RNG changed");
    }
    std::cout << "FIFA settings and both filters matched for four switches, legacy headers and truncated data\n";
}

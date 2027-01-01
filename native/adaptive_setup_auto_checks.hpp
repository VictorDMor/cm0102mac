// Use the snapshot in place of a freshly created world. Keep the real
// file reader, random draws and early save failure on a temporary volume.
struct AutoBoundary {
    static inline AutoBoundary* active{};
    decltype(dispatch_probe) previous = dispatch_probe;
    unsigned worlds{}, saves{}, releases{}, diskChecks{}, removals{};
    bool manager{}, menu{};
    unsigned person{}, club{}, exits{};
    std::string output;
    AutoBoundary() {
        require(!previous && !active, "Another configuration fixture is active");
        active = this;
        dispatch_probe = answer;
    }
    ~AutoBoundary() { active = nullptr; dispatch_probe = previous; }
    static bool answer(State& s) {
        auto& test = *active;
        guest::Cpu c(s);
        unsigned result = 0;
        switch (s.pc) {
        case 0x10343630:
            require(c.r(3) == !test.manager && !test.worlds++, "Quick start create");
            result = 1;
            break;
        case 0x103414d0:
            test.person = c.r(3);
            require(test.manager && test.person && c.r(4), "Appointment arguments");
            test.club = c.r(4);
            break;
        case 0x1034ba30:
            require(test.worlds && !test.saves++ && c.r(4) == 23, "Quick start version");
            for (auto p = c.r(3); c.u8(p); ++p) {
                require(test.output.size() < 255, "Quick start destination");
                test.output += char(c.u8(p));
            }
            return false; // Run the real save up to its free-space test.
        case 0x1073afc0:
            require(test.saves && !test.diskChecks++ && !c.r(3), "Quick start free space");
            break;
        case 0x10776690:
            require(test.diskChecks && !test.removals++ && c.u8(c.toc(-0x63cc)), "Quick start removal");
            for (unsigned i = 0; i <= test.output.size(); ++i)
                require(c.u8(c.r(3) + i) == std::uint8_t(test.output[i]), "Remove only the attempted archive");
            result = unsigned(-1);
            break;
        case 0x1034dea0:
            require(test.saves && !test.releases++ && c.r(3) == 1, "Quick start cleanup");
            break;
        case 0x1076f7d0:
            require(test.menu && test.releases && !test.exits++ && !c.r(3), "Quick start exit status");
            break;
        case 0x10340d40:
        case 0x10769b60: throw std::runtime_error("Unexpected automatic setup alert");
        default: return false;
        }
        c.set(3, result);
        c.finish();
        return true;
    }
};
inline void compare_automatic(const char* path) {
    constexpr unsigned prepare = 0x10341cb0, read = 0x10341f50, draw = 0x10342c80;
    enum class Mode { direct, manager, batch, existing, menu };
    const auto run = [&](bool original, const std::string& config, unsigned active, unsigned playable,
                         unsigned flags, Mode mode) {
        const bool manager = mode == Mode::manager, menu = mode == Mode::menu;
        const bool exists = mode == Mode::existing, batch = mode >= Mode::batch;
        Temporary sandbox;
        TransferScene t(path, sandbox.path);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : {prepare, read, draw}) routes.entry_original[setup_start::Index::find(pc)] = original;
        const auto hits = [&](unsigned pc) {
            const auto i = setup_start::Index::find(pc);
            return counts[i] - before[i];
        };
        const auto table = c.u32(c.toc(-0x7b98)), size = c.u32(c.toc(-0x7b04));
        const auto settings = c.u32(c.toc(-0x7ac8));
        require(table && size == 213 && settings, "Automatic setup tables");
        for (unsigned i = 0; i < size; ++i) c.put8(table + i * 0x128 + 0x120, 0);
        for (int key : {-0x62b8, -0x62b4, -0x64c4}) c.put32(c.toc(key), 0);
        for (int key : {-0x62c8, -0x743c, -0x62d0, -0x63cc, -0x63d0}) c.put8(c.toc(key), 0);
        c.put32(settings + 4, c.u32(settings + 4) | 0x20000000);
        const auto buffer = t.invoke(0x107735f0, {256});
        require(buffer, "Automatic configuration paths");
        const auto host = [&](const std::string& name) {
            const auto result = t.s.platform->guest_file_path(name);
            const auto root = std::filesystem::canonical(sandbox.path).string() + "/";
            require(result && std::filesystem::weakly_canonical(*result).string().starts_with(root),
                    "Automatic setup temporary volume");
            return *result;
        };
        const auto write = [&](const std::string& name, const std::string& contents) {
            auto disk = host(name);
            std::filesystem::create_directories(disk.parent_path());
            std::ofstream f(disk, std::ios::binary);
            f << contents;
            f.close();
            require(f && host(name) == disk, "Automatic setup temporary file");
        };
        write(":Sample.cfg", config);
        std::string batchFile = ":Batch.ini";
        if (menu) {
            batchFile.clear();
            for (auto p = c.toc(-0x4e18) + 0xcd; c.u8(p); ++p) {
                require(batchFile.size() < 64, "Startup config name");
                batchFile += char(c.u8(p));
            }
            c.put8(c.toc(-0x7410), 0);
            c.put32(c.u32(t.manager + 0x10) + 0x14, 0);
            c.put32(t.manager + 0x2581a0, 0);
            c.put16(t.manager + 0x25819e, -3);
            routes.entry_original[setup_start::Index::find(0x10334940)] = original;
        }
        if (batch) write(batchFile, "AUTO_SETUP=:Sample.cfg\r");
        const std::string name = batch ? batchFile : ":Sample.cfg", stem = "Sample";
        for (unsigned i = 0; i <= name.size(); ++i) c.put8(buffer + i, name[i]);
        for (unsigned i = 0; i <= stem.size(); ++i) c.put8(buffer + 128 + i, stem[i]);
        if (manager) c.put32(t.manager + 4, 0);
        const std::string output = "CM 01-02:Quickstarts:Sample.qst";
        if (exists) write(output, "retain");
        AutoBoundary gate;
        gate.manager = manager;
        gate.menu = menu;
        const auto cursor = c.u32(c.toc(-0x7b84));
        const auto result = menu ? t.invoke(0x10334940, {unsigned(-1)}) :
                            batch ? t.invoke(prepare, {buffer}) : t.invoke(read, {buffer, manager ? 0 : buffer + 128});
        const auto value = [&](int key) { return c.u32(c.toc(key)); };
        const auto primary = value(-0x64c4);
        const bool start = flags & 2, saving = start && !manager;
        require(hits(prepare) == batch && hits(read) == !exists && (!menu || hits(0x10334940) == 1),
                "Automatic configuration routes");
        require(value(-0x62b8) == active && value(-0x62b4) == playable &&
                    (primary ? c.u8(primary + 0x120) : 0) == flags, "Automatic league selection");
        require(gate.worlds == start && gate.saves == saving && gate.diskChecks == saving &&
                    gate.removals == saving && gate.releases == saving && gate.exits == menu &&
                    c.u8(c.toc(-0x63cc)) == saving && (!saving || gate.output == output),
                "Automatic setup zero-space failure");
        require(result == (menu ? 0 : exists || start), "Automatic setup return");
        require(std::filesystem::file_size(host(":Sample.cfg")) == config.size() &&
                    (!batch || std::filesystem::is_regular_file(host(batchFile))), "Automatic setup retained config");
        if (exists) {
            std::ifstream f(host(output), std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(f)), {});
            require(bytes == "retain", "Existing quick start was modified");
        } else require(!std::filesystem::exists(host(output)), "Unexpected quick start archive");
        unsigned human = 0;
        if (manager) {
            require(gate.person && c.u32(t.manager + 4) == gate.person && c.u32(gate.club + 0x2c) == primary &&
                        c.u32(gate.person + 12) == primary && value(-0x7b84) == cursor + 4, "Automatic club draw");
            const auto index = c.u32(gate.person) - value(-0x7be4) + 16;
            require(index < 16, "Automatic human index");
            human = c.u32(value(-0x7a54)) + index * 0xa65c;
            require(c.u8(human + 0x9984) == 1, "Automatic manager holiday");
        }
        auto bytes = t.records({{table, size * 0x128}, {settings, 0x140}, {c.toc(-0x64c4), 4},
                                {c.toc(-0x62b8), 4}, {c.toc(-0x62b4), 4}, {c.toc(-0x642c), 1},
                                {c.toc(-0x7448), 1}, {c.toc(-0x743c), 1}, {c.toc(-0x62d0), 1},
                                {gate.person, 0x70}, {gate.club, 0x248}, {human, 0xa65c}});
        if (manager) {
            c.put32(c.toc(-0x7b84), value(-0x7b88));
            for (auto limit : {0u, 7u, 65536u, 0xffff0000u, 0x80000000u, 0xffffffffu}) {
                const auto sample = t.invoke(draw, {limit});
                for (unsigned i = 0; i < 32; i += 8) bytes.push_back(sample >> i);
                const auto state = random_state(t.s);
                bytes.insert(bytes.end(), state.begin(), state.end());
            }
            require(hits(draw) == 6, "Setup draw route");
        }
        return bytes;
    };
    const auto check = [&](const std::string& config, unsigned active, unsigned playable, unsigned flags,
                           Mode mode = Mode::direct) {
        const auto reference = run(true, config, active, playable, flags, mode);
        require(reference == run(false, config, active, playable, flags, mode), "Automatic setup records and RNG");
    };
    const std::string fg = "FOREGROUND_LEAGUES=", bg = "BACKGROUND_LEAGUES=";
    check(fg + "ENG\r", 1, 1, 6);
    check(fg + "ASIA, EUROPE\r", 14, 14, 6);
    check(fg + "FOOTBALL\r", 26, 26, 6);
    check(fg + "OTHER,ENG\r", 1, 1, 0);
    check("DATABASE=MINIMUM\r" + bg + "BRA\r" + fg + "BRA\r", 1, 1, 2);
    check("DATABASE=MINIMUM\r" + fg + "BRA\r" + bg + "BRA\r", 1, 0, 1);
    check("DATABASE=NORMAL\r" + bg + "BRA\r" + fg + "BRA\r", 1, 0, 5);
    check("DATABASE=NORMAL\r" + fg + "BRA\r" + bg + "BRA\r", 1, 1, 6);
    check("ON_HOLIDAY=YES\r" + fg + "BRA\r", 1, 1, 6, Mode::manager);
    check(fg + "BRA\r", 0, 0, 0, Mode::existing);
    check(fg + "BRA\r", 1, 1, 6, Mode::batch);
    check(fg + "BRA\r", 1, 1, 6, Mode::menu);
    std::cout << "Automatic setup matched for 12 files, 2 club draws, 6 pool calls and the zero-space exit\n";
}

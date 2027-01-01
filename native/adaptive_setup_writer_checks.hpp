// The writer is invoked on disposable ref-week copies. Keep real files,
// table serializers, transaction, progress order and cleanup. Suppress UI.
struct WriterBoundary {
    static inline WriterBoundary* active{};
    decltype(dispatch_probe) previous = dispatch_probe;
    unsigned progress{}, tables{};
    std::filesystem::path disrupt;
    bool moved{}, nested{}, releaseProbe{};
    WriterBoundary() {
        require(!previous && !active, "Unexpected writer observer");
        active = this;
        dispatch_probe = observe;
    }
    ~WriterBoundary() {
        dispatch_probe = previous;
        active = nullptr;
    }
    static bool observe(State& s) {
        guest::Cpu c(s);
        auto& test = *active;
        if (s.pc == 0x1073afc0 && (c.lr() == 0x1034bab0 || c.lr() == 0x1034bcc8) && !test.nested &&
            s.platform->quick_save_quiet_progress()) {
            // Simulate a second request during the first progress check.
            // The outer writer must keep the transaction and its own frame.
            test.nested = true;
            const auto registers = s.registers;
            const auto sp = c.sp();
            c.set(3, c.r(15));
            c.set(4, 22);
            c.call(0x1034ba30, return_sentinel);
            require(!c.r(3) && c.sp() == sp && s.platform->quick_save_quiet_progress(),
                    "Nested save disturbed the quiet writer");
            s.registers = registers;
            s.pc = 0x1073afc0;
            if (test.releaseProbe) dispatch_probe = nullptr;
        }
        if (!test.disrupt.empty() && !test.moved && c.lr() == 0x1034ddc4 && s.pc == 0x10739d60) {
            std::filesystem::rename(test.disrupt, test.disrupt.parent_path() / "interrupted");
            test.moved = true;
        }
        switch (s.pc) {
        case 0x10743120:
            require(!s.platform->quick_save_quiet_progress(), "Quiet save tried to draw progress");
            if (c.lr() >= 0x1034bd3c && c.lr() <= 0x1034dc4c) {
                require(c.r(5) == ++test.progress && c.r(6) == 37, "Writer progress order");
            } else if (c.lr() >= 0x100ac02c && c.lr() <= 0x100af520) {
                require(c.r(5) == test.tables++ && c.r(6) == 24, "Table progress order");
            }
            c.set(3, 1);
            c.finish();
            return true;
        case 0x1076f7d0:
        case 0x10769b60: throw std::runtime_error("Unexpected dialog during save at " + hex_address(c.lr()));
        default: return false;
        }
    }
};

inline void compare_writer(const char* path) {
    enum class Mode { direct, staged, interrupt, quick, quickUnobserved };
    const auto test = [&](bool original, unsigned kind, Mode mode, bool raw) {
        const bool replace = mode != Mode::direct;
        const bool interrupt = mode == Mode::interrupt;
        const bool quick = mode == Mode::quick || mode == Mode::quickUnobserved;
        Temporary sandbox;
        TransferScene t(path, sandbox.path);
        auto& c = t.c;
        auto& s = t.s;
        auto& routes = setup_start_diagnostics(s);
        constexpr auto writer = 0x1034ba30u;
        const auto index = setup_start::Index::find(writer);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto first = counts[index];
        routes.entry_original[index] = original;
        const auto settings = c.u32(c.toc(-0x7ac8)) + 4;
        const auto text = [&](unsigned at) {
            std::string result;
            while (at && c.u8(at)) {
                require(result.size() < 255, "Unterminated archive path");
                result += char(c.u8(at++));
            }
            return result;
        };
        const auto root = std::filesystem::canonical(sandbox.path).string() + "/";
        const auto host = [&](const std::string& name) {
            auto target = s.platform->guest_file_path(name);
            require(target && std::filesystem::weakly_canonical(*target).string().starts_with(root),
                    "Archive path must stay under the temporary root");
            return *target;
        };
        const auto read = [](const auto& source) {
            std::ifstream stream(source, std::ios::binary);
            require(bool(stream), "Archive file");
            std::vector<char> data(std::filesystem::file_size(source));
            stream.read(data.data(), data.size());
            require(bool(stream), "Archive read");
            return data;
        };
        const auto strings = c.toc(-0x4e18);
        const auto buffer = t.invoke(0x107735f0, {256});
        require(buffer, "Archive path allocation");
        const auto assign = [&](const std::string& v) {
            require(v.size() < 256, "Guest path bounds");
            for (unsigned i = 0; i <= v.size(); ++i) c.put8(buffer + i, v[i]);
        };
        const auto duplicate = [&](const std::string& v) {
            assign(v);
            return t.invoke(0x107395f0, {buffer});
        };
        const auto key = duplicate("temp");
        const auto folder = duplicate("CM User Data:Temp:");
        t.invoke(0x1074df30, {c.toc(-0x3e70), key, folder});
        const auto tmp = text(t.invoke(0x10746280, {strings + 0x1101, strings + 0x130}));
        require(tmp == "CM User Data:Temp:", "Archive auxiliary volume");
        auto aux = host(tmp + "Note.tmp");
        std::filesystem::create_directories(aux.parent_path());
        { std::ofstream marker(aux); marker << "auxiliary"; }
        const std::string name = kind == 22 ? "CM User Data:Saved.sav" : "CM User Data:Sample.qst";
        const auto file = host(name);
        std::filesystem::create_directories(file.parent_path());
        if (replace) { std::ofstream prior(file); prior << "old"; }
        assign(name);
        c.put32(settings, (c.u32(settings) & ~0x60008000u) | (replace ? 0x20000000u : 0) | (raw ? 0x8000u : 0));
        c.put8(c.toc(-0x63cc), 0);
        c.put8(c.toc(-0x63d0), 0);
        c.put8(c.toc(-0x63c0), 0);
        c.put8(c.toc(-0x6434), 1);
        const auto saved = c.toc(-0x63c8);
        c.put16(saved, 72);
        c.put16(saved + 2, 1998);
        const auto before = s.memory.copy_out(saved, 5);
        WriterBoundary probe;
        if (interrupt) probe.disrupt = host("CM User Data:temp_save_file.sav");
        bool alerted{};
        s.platform->set_quick_save_alert_observer([&](const auto&) { alerted = true; });
        const auto write = [&] {
            c.set(3, buffer);
            c.set(4, kind);
            s.budget = s.executed + 8000000000ull;
            c.call(writer, return_sentinel);
        };
        // DATABASE.CPP saves 460 bytes already on the guest stack. Both
        // second writes must start with the same incoming bytes. A previous
        // filesystem call can otherwise leave different scratch bytes.
        const auto indexBlock = c.sp() - 0x1790 - 0x40 - 0xe00 + 0x600;
        auto incoming = s.memory.copy_out(indexBlock, 0x1cc);
        write();
        require(c.r(3) == !interrupt && probe.progress == 37 && probe.tables == 24 && probe.moved == interrupt,
                "Writer outcome");
        if (quick) {
            s.platform->quick_save_note_boundary(s);
            require(s.platform->quick_save_request(s) && s.platform->quick_save_prepare_path_at(s, buffer, true) &&
                        s.platform->quick_save_quiet_progress(), "Begin quiet quick save");
            host(text(buffer));
            for (unsigned i = 0; i < incoming.size(); ++i) incoming[i] = std::uint8_t(i * 17 + 11);
            s.memory.copy_in(indexBlock, incoming);
            probe.progress = 0;
            probe.releaseProbe = mode == Mode::quickUnobserved;
            write();
            require(c.r(3) == 1 && text(buffer) == name && !s.platform->quick_save_busy() && !probe.progress,
                    "Quiet replacement and path restore");
        }
        require(!alerted && probe.nested == quick && counts[index] == first + 1 + 2 * quick &&
                    s.platform->quick_save_available() == (kind == 22 && !interrupt),
                "Archive writer activation or quick-save status");
        require(host(name) == file && host(tmp + "Note.tmp") == aux && !c.u8(c.toc(-0x63cc)) &&
                    !c.u8(c.toc(-0x63d0)), "Writer folder and space flags");
        auto data = read(file);
        auto fame = read(host("CM User Data:Files:CM3 Hall Of Fame"));
        require(fame.size() == 324012, "Writer Hall of Fame extent");
        if (interrupt) {
            require(data == std::vector<char>{'o', 'l', 'd'} && !c.u8(c.toc(-0x63c0)) && c.u8(c.toc(-0x6434)) &&
                        s.memory.copy_out(saved, 5) == before, "Failed replacement changed original or save markers");
            data = read(file.parent_path() / "interrupted");
        } else {
            require(c.u8(c.toc(-0x63c0)) && !c.u8(c.toc(-0x6434)) &&
                        s.memory.copy_out(saved, 5) == s.memory.copy_out(c.toc(-0x7b80), 5), "Save markers");
        }
        require(data.size() > 10000000 && data.at(0) == (raw ? 3 : 4) && unsigned(data.at(1)) == kind,
                "Incomplete ref-week archive or wrong mode");
        if (quick) {
            // Check the saved index even when compression changes the
            // physical offset. Use the actual archive reader to recover it.
            const auto member = duplicate("index.dat");
            assign(name);
            const auto fileHandle = t.invoke(0x107475b0, {buffer, member, 0, 22, 4});
            constexpr unsigned prefix = 8 + 22 * 68 + 1, length = prefix + 0x1cc;
            const auto bytes = t.invoke(0x107735f0, {length});
            require(fileHandle && bytes && t.invoke(0x10747a80, {bytes, 1, length, fileHandle}) == length &&
                        c.u8(bytes + prefix - 1) == 1 && s.memory.copy_out(bytes + prefix, 0x1cc) == incoming,
                    "Incoming index bytes");
            c.put32(bytes, fileHandle);
            t.invoke(0x10747900, {bytes});
        }
        return std::tuple{std::move(data), std::move(fame), random_state(s), s.heap_end};
    };
    const auto compare = [&](unsigned kind, Mode mode, bool raw) {
        const auto expected = test(true, kind, mode, raw);
        require(test(false, kind, mode, raw) == expected, "Archive bytes, Hall of Fame, RNG or heap end");
        return std::get<0>(expected).size();
    };
    for (bool raw : {true, false}) {
        const auto start = compare(23, Mode::direct, raw);
        const auto career = compare(22, Mode::staged, raw);
        std::cout << "Archive writer " << (raw ? "raw" : "compressed") << " quick start " << start
                  << " career " << career << " bytes matched\n";
    }
    compare(22, Mode::interrupt, false);
    compare(22, Mode::quick, false);
    compare(22, Mode::quickUnobserved, false);
    std::cout << "Failed replacement kept the old save and markers, quiet save preserved the incoming index block\n";
}

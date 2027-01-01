// Real archive round trips on fresh copies of the ref-week world. Only
// window drawing and explicitly named allocation or space failures are
// intercepted. The folder service, files, world tables and RNG stay live.
enum class LoadTrial { career, quick, disk, lastMemory, media, knowledge, unmasked };
struct LoaderBoundary {
    static inline LoaderBoundary* active{};
    decltype(dispatch_probe) previous = dispatch_probe;
    LoadTrial trial;
    bool loading{}, injected{};
    unsigned steps{}, saved{}, dialogs{};
    explicit LoaderBoundary(LoadTrial trial) : trial(trial) {
        require(!previous && !active, "Unexpected loader observer");
        active = this;
        dispatch_probe = observe;
    }
    ~LoaderBoundary() {
        dispatch_probe = previous;
        active = nullptr;
    }
    static bool observe(State& s) {
        auto& p = *active;
        guest::Cpu c(s);
        const auto back = c.lr();
        const auto reply = [&](unsigned result) {
            c.set(3, result);
            c.finish();
            return true;
        };
        if (s.pc == 0x10743120) {
            if (back >= 0x10346e2c && back <= 0x1034b844) {
                ++p.steps;
                require(p.loading && s.platform->career_loading() && !s.platform->career_present() &&
                            c.r(5) == std::min(p.steps, 45u) && c.r(6) == 45, "Reload progress");
            } else if (back >= 0x1034bd3c && back <= 0x1034dc4c) {
                require(!p.loading && c.r(5) == ++p.saved && c.r(6) == 37, "Resave progress");
            }
            return reply(1);
        }
        if (p.loading && !p.injected) {
            if (p.trial == LoadTrial::disk && s.pc == 0x1073afc0 && back == 0x10346bfc) {
                require(s.platform->career_loading() && s.platform->career_present(), "Previous world lost before preflight");
                p.injected = true;
                return reply(24);
            }
            if (p.trial == LoadTrial::lastMemory && s.pc == 0x1073b0b0 && back == 0x1034b810) {
                p.injected = true;
                return reply(1);
            }
            if (s.pc == 0x10773520 && ((p.trial == LoadTrial::media && back == 0x1034b1e0) ||
                    ((p.trial == LoadTrial::knowledge || p.trial == LoadTrial::unmasked) && back == 0x1034b2e4))) {
                require(c.r(3) == (p.trial == LoadTrial::media ? 24u : 64u), "Injected service size");
                p.injected = true;
                return reply(0);
            }
        }
        if (p.loading && s.pc == 0x10769b60 && p.trial == LoadTrial::media && back == 0x1034b254) {
            ++p.dialogs;
            return reply(0);
        }
        if (s.pc == 0x1076f7d0 || s.pc == 0x10769b60)
            throw std::runtime_error("Unexpected dialog during archive round trip at " + hex_address(back));
        return false;
    }
};

inline void compare_loader(const char* path, const std::filesystem::path& source, const std::filesystem::path& runtime) {
    using Trial = LoadTrial;
    const auto test = [&](bool original, Trial trial, bool raw) {
        const bool quick = trial == Trial::quick;
        const bool disk = trial == Trial::disk, memory = trial == Trial::lastMemory, media = trial == Trial::media;
        const bool missing = trial == Trial::knowledge || trial == Trial::unmasked;
        const bool loaded = !disk && !memory && !media;
        const bool masked = trial != Trial::unmasked;
        Temporary sandbox;
        const auto game = sandbox.path / "game";
        std::filesystem::copy(source / "Extras", game / "Extras", std::filesystem::copy_options::recursive);
        std::filesystem::create_directories(game / "Data");
        for (const auto* data : {"language.ldb", "weather.cfg"})
            std::filesystem::copy_file(source / "Data" / data, game / "Data" / data);
        ArchiveScene t(path, sandbox.path);
        auto& s = t.s;
        auto& c = t.c;
        const auto word = [&](int slot) { return c.u32(c.toc(slot)); };
        constexpr auto reader = 0x10346bc0u, writer = 0x1034ba30u;
        auto& routes = setup_start_diagnostics(s);
        const auto r = setup_start::Index::find(reader), w = setup_start::Index::find(writer);
        routes.entry_original[r] = routes.entry_original[w] = original;
        const auto& calls = original ? routes.original_calls : routes.returns;
        const auto first = calls[r], writes = calls[w];
        // The captured world already has its names in memory. Give the
        // writer its matching on-disk language member in the private folder.
        std::filesystem::copy_file(runtime / "Files/Data/eng.lng", t.aux.parent_path() / "eng.lng");
        const std::string name = quick ? "CM User Data:Sample.qst" : "CM User Data:Saved.sav";
        const auto file = t.host(name);
        std::filesystem::create_directories(file.parent_path());
        t.assign(name);
        const auto settings = word(-0x7ac8) + 4;
        c.put32(settings, (c.u32(settings) & ~0x60008000u) | 0x20000000u | (raw ? 0x8000u : 0));
        c.put8(c.toc(-0x797c), masked);
        c.put8(c.toc(-0x741c), 1);
        c.put8(c.toc(-0x63cc), 0);
        c.put8(c.toc(-0x63d0), 0);
        const auto date = s.memory.copy_out(c.toc(-0x7b80), 5);
        const auto counts = [&] { return std::array{word(-0x7b50), word(-0x7be4), word(-0x74d4), word(-0x7b04)}; };
        const auto before = counts();
        s.platform->career_load_reset();
        LoaderBoundary probe(trial);
        require(t.runArchive(writer, quick ? 23 : 22) == 1 && probe.saved == 37 && calls[w] == writes + 1,
                "Build load fixture");
        auto archive = t.readFile(file);
        require(archive.size() > 10000000 && archive[0] == (raw ? 3 : 4) && archive[1] == (quick ? 23 : 22),
                "Reload fixture header");
        // A preflight failure returns to the current world. Other trials
        // follow the startup path with no current manager or services.
        if (!disk) {
            require(t.invoke(0x1034dea0, {1}), "Release saved world");
            c.put32(t.manager + 4, 0);
        }
        c.put8(c.toc(-0x743c), quick);
        probe.loading = true;
        const auto result = t.runArchive(reader);
        probe.loading = false;
        require(result == loaded && calls[r] == first + 1 && !s.platform->career_loading() &&
                    s.platform->career_present() == (loaded || disk), "Reload result or platform lifecycle");
        require(probe.steps == (disk ? 0u : memory ? 45u : media ? 40u : 46u) && probe.dialogs == unsigned(media) &&
                    probe.injected == (disk || memory || media || missing) &&
                    c.u8(c.toc(-0x63cc)) == disk && c.u8(c.toc(-0x63d0)) == memory, "Reload failure boundary");
        std::vector<std::uint8_t> tables;
        const auto take = [&](unsigned at, unsigned size) {
            const auto bytes = s.memory.copy_out(at, size);
            tables.insert(tables.end(), bytes.begin(), bytes.end());
        };
        if (loaded || disk) {
            require(counts() == before && s.memory.copy_out(c.toc(-0x7b80), 5) == date, "Reloaded counts or date");
            require(word(-0x7b94) && bool(word(-0x7978)) == !missing && c.u8(c.toc(-0x797c)) == masked,
                    "Reloaded media and manager knowledge");
            take(word(-0x7be8), before[0] * 0x248);
            take(word(-0x7be0), before[1] * 0x70);
            take(word(-0x7b38), before[2] * 0x48);
            take(word(-0x7b98), before[3] * 0x128);
            take(word(-0x7b9c), word(-0x62d8) * 100);
            take(word(-0x7984), word(-0x62dc) * 8);
            take(word(-0x765c), before[0] * 4);
            take(c.toc(-0x63c8), 5);
        }
        decltype(archive) resaved;
        if (loaded && !quick) {
            require(!t.invoke(0x10354eb0, {}) && c.u32(t.manager + 4), "Restore the manager before saving again");
            require(s.platform->quick_save_available() && s.platform->career_save_path() == name, "Reloaded destination");
            const std::string next = "CM User Data:Next.sav";
            const auto target = t.host(next);
            t.assign(next);
            t.seedIndex();
            probe.saved = 0;
            bool fault = false;
            try {
                require(t.runArchive(writer, 22) == 1, "Save the restored career");
            } catch (const std::runtime_error& e) {
                if (trial != Trial::knowledge || std::string_view(e.what()) != "Unmapped data access at 0x00000000" ||
                    c.lr() != 0x106fd7e8) throw;
                fault = true;
            }
            require(fault == (trial == Trial::knowledge) && probe.saved == (fault ? 31u : 37u) &&
                        std::filesystem::exists(target) == !fault, "Knowledge failure on the next save");
            if (!fault) resaved = t.readFile(target);
        }
        require(t.readFile(file) == archive, "Reload or resave altered its source");
        return std::tuple{std::move(archive), std::move(tables), random_state(s), s.allocated, s.available,
                          s.heap_end, s.memory_error, before, std::move(resaved)};
    };
    const auto compare = [&](Trial trial, bool raw = false) {
        const auto reference = test(true, trial, raw);
        const auto actual = test(false, trial, raw);
        require(reference == actual, "Archive round trip changed files, tables, RNG or allocation map");
        return std::get<7>(actual);
    };
    for (bool raw : {true, false}) {
        const auto counts = compare(Trial::career, raw);
        require(compare(Trial::quick, raw) == counts, "Quick start and career counts");
        std::cout << "Reloaded " << (raw ? "raw" : "compressed") << " career and quick start. Clubs " << counts[0]
                  << " staff " << counts[1] << " players " << counts[2] << " nations " << counts[3] << '\n';
    }
    for (const auto trial : {Trial::disk, Trial::lastMemory, Trial::media, Trial::knowledge, Trial::unmasked})
        compare(trial);
    std::cout << "Matched disk, final memory and media failures. Missing knowledge failed on resave only with masking\n";
}

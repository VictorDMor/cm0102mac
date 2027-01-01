#pragma once

// Included by the season fixture. Each route gets a clean process, the same
// seed and a private copy of the season packs. Only the progress display is
// replaced. The game builds the leagues, schedules and services itself.
struct CreationTrial {
    unsigned year = 0;
    bool reference = false;
    bool deny_knowledge = false;
    bool active = false;
    unsigned steps = 0;
    unsigned denied = 0;

    void select(std::string_view pack, std::string_view route) {
        deny_knowledge = pack == "missing";
        require(pack == "2000" || pack == "2001" || pack == "2002" || deny_knowledge, "Unknown creation pack");
        require(route == "reference" || route == "native", "Unknown creation route");
        year = pack == "2000" ? 2000 : pack == "2002" ? 2002 : 2001;
        reference = route == "reference";
    }

    bool observe(State& s) {
        if (!active) return false;
        guest::Cpu c(s);
        if (s.pc == 0x10743120) {
            if (c.lr() >= 0x1034422c && c.lr() <= 0x10346adc) {
                // The original repeats labels 27 and 44.
                ++steps;
                const auto label = steps <= 27 ? steps : std::min(steps - 1, 44u);
                require(c.r(5) == label && c.r(6) == 44 && c.r(7) == unsigned(-1), "Career progress sequence");
            }
            c.set(3, 1);
            c.finish();
            return true;
        }
        if (deny_knowledge && s.pc == 0x10773520 && c.lr() == 0x10346598) {
            require(steps == 40 && c.r(3) == 64, "Wrong allocation rejected during career creation");
            ++denied;
            c.set(3, 0);
            c.finish();
            return true;
        }
        return false;
    }

    void build(State& s, const std::filesystem::path& runtime);
};
CreationTrial creation_trial;

void CreationTrial::build(State& s, const std::filesystem::path& runtime) {
    guest::Cpu c(s);
    const auto descriptors = c.toc(-0x7b44);
    constexpr unsigned england = 14;
    for (unsigned i = 0; i < 34; ++i) {
        if (const auto nation = c.u32(descriptors + i * 0x4c))
            c.put8(nation + 0x120, i == england ? 6 : 0);
    }
    const auto primary = c.u32(descriptors + england * 0x4c);
    require(primary != 0, "Missing England descriptor");
    c.put32(c.toc(-0x64c4), primary);
    c.put32(c.toc(-0x62b4), 1);
    c.put8(c.toc(-0x743c), 1);
    c.put8(c.toc(-0x797c), 1);

    constexpr auto entry = 0x10343630u;
    const auto index = setup_start::Index::find(entry);
    auto& routes = setup_start_diagnostics(s);
    const auto originals = routes.original_calls[index], returns = routes.returns[index];
    routes.entry_original[index] = reference;
    active = true;
    const auto result = invoke(s, entry, {0, c.toc(-0x743c)});
    active = false;
    require(routes.original_calls[index] == originals + reference && routes.returns[index] == returns + !reference,
            "New career took the wrong route");
    require(result == 1 && steps == 46 && denied == unsigned(deny_knowledge), "New career did not finish");
    const auto cell = [&](int slot) { return c.u32(c.toc(slot)); };
    require(s.platform->career_present() && c.u8(c.toc(-0x79e4)) == 1 && !c.u8(c.toc(-0x63c0)),
            "New career was not published");
    // The original checks the previous media allocation. Record this quirk
    // even in the run that deliberately leaves the knowledge service null.
    require(cell(-0x7b94) && (cell(-0x7978) == 0) == deny_knowledge, "Unexpected service allocation");
    const auto today = c.toc(-0x7b80), start = c.toc(-0x7a9c);
    require(c.u16(today + 2) == year && c.u16(today) == c.u16(start) && c.u16(start + 2) == year,
            "World has not reached the selected start date");
    const auto clubs = cell(-0x7b50), staff = cell(-0x7be4), players = cell(-0x74d4), nations = cell(-0x7b04);
    require(clubs > 1000 && staff > players && players > 5000 && nations == 213, "Incomplete world tables");

    const auto directory = runtime / "comparison";
    require(std::filesystem::create_directory(directory), "Creation comparison directory must be new");
    const auto save = [&](const char* name, const std::vector<std::uint8_t>& bytes) {
        std::ofstream out(directory / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        out.close();
        require(bool(out) && !bytes.empty(), "Could not write creation comparison");
    };
    const auto table = [&](const char* name, unsigned address, unsigned length) {
        require(address && length, "Empty creation table");
        save(name, s.memory.copy_out(address, length));
    };
    table("clubs", cell(-0x7be8), clubs * 0x248);
    table("staff", cell(-0x7be0), staff * 0x70);
    table("players", cell(-0x7b38), players * 0x48);
    table("nations", cell(-0x7b98), nations * 0x128);
    table("index", cell(-0x7b9c), cell(-0x62d8) * 100);
    table("table", cell(-0x7984), cell(-0x62dc) * 8);
    table("links", cell(-0x765c), clubs * 4);
    table("today", today, 5);
    table("start", start, 5);
    table("rules", descriptors, 34 * 0x4c);
    save("rng", random_state(s));
    std::ofstream info(directory / "services");
    info << s.heap_end << ' ' << cell(-0x7b94) << ' ' << cell(-0x7978) << '\n';
    info.close();
    require(bool(info), "Could not write creation service addresses");
    std::cout << "Career " << year << " day " << c.u16(today) << " clubs " << clubs << " staff " << staff
              << " players " << players << " nations " << nations << " updates " << steps << " denied " << denied << '\n';
}

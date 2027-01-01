// Follow the actual transition vectors installed by the constructors.
// Collect against an empty division, with no manager or player nominees.
// Dedicated cases also exercise real nominations and publication dates.
void callbacks(const State& initial) {
    auto s = clone(initial);
    Cpu c(*s);
    constexpr Word empty = world_scratch + 0x2100, fixture = world_scratch + 0x2500,
                   today = world_scratch + 0x3000;
    c.put16(today, 126);
    c.put16(today + 2, 2001);
    c.put8(empty + 67, 2);
    const Word leagues = c.u32(c.toc(-0x7b5c));
    for (int cell : {-0x67a0, -0x67a4, -0x67a8, -0x67ac, -0x6874, -0x67c0, -0x67c4,
                     -0x67c8, -0x67cc, -0x6894, -0x6898, -0x7a44, -0x698c, -0x699c, -0x69b0,
                     -0x69b4, -0x6a4c, -0x6a50, -0x7b58, -0x69fc, -0x6acc, -0x6ac8, -0x6ae8}) {
        c.put32(leagues + 4 * c.u32(c.toc(cell)), empty);
    }
    const auto division = c.u32(c.toc(-0x67a0));
    c.put32(fixture + 20, c.u32(c.toc(-0x7bbc)) + division * 108);

    World w(*s);
    Cpu cpu(w.state());
    const auto exercise = [&](const CountryBook& book) {
        build(w, book);
        const Word group = address(book.nation.id);
        auto entry = [&](Word offset) { return cpu.u32(cpu.u32(cpu.u32(group) + offset)); };
        w.invoke(entry(12), {group, today});
        if (entry(16) != 0x10444550) w.invoke(entry(16), {group, fixture, 0});
        // The Russian constructor does not create player ratings.
        // Supply an empty history to exercise its separate selector.
        w.invoke_with(entry(20), {group}, {}, [&](State& state, auto execute) {
            if (book.nation.id == owner::russia.id) Cpu(state).put32(group + 12, world_scratch + 0x3200);
            return execute();
        });
        if (entry(24) != 0x10000700) w.invoke(entry(24), {group, 0});
    };
    for (const auto& book : books) exercise(book);
    for (const auto& book : legacyBooks) exercise(book);
    w.compare("National award callbacks");
    std::cout << "National award calls " << w.checked_calls() << " across " << owner::entries.size() << " entries\n";
}

// One missing database key per variant. Exercise their combinations
// through the real manager constructor, not only the concrete classes.
void variants(const State& initial) {
    constexpr Word manager = world_scratch + 0x3500;
    constexpr int keys[] = {-0x70fc, -0x70d8, -0x70f0};
    constexpr const owner::Country* current[] = {&owner::finland, &owner::france, &owner::ireland};
    for (unsigned mask = 0; mask < 8; ++mask) {
        auto s = clone(initial);
        Cpu c(*s);
        const auto nations = c.u32(c.toc(-0x7b98));
        for (const auto& book : books) c.put8(nations + 296 * c.u32(c.toc(book.nation.nation)) + 0x120, 0);
        for (unsigned i = 0; i < 3; ++i) {
            c.put8(nations + 296 * c.u32(c.toc(current[i]->nation)) + 0x120, 1);
            if (mask & (1u << i)) c.put32(c.toc(keys[i]), Word(-1));
            else require(c.u32(c.toc(keys[i])) != Word(-1), "Current award key");
        }
        World w(*s);
        const Word entry = (mask & 1) ? owner::oldFinland.entry : owner::finland.entry;
        w.invoke_with(0x104365b0, {manager, 0}, {}, [](State&, auto execute) { return execute(); }, {entry, 1});
        Cpu out(w.state());
        const Word groups = out.u32(manager + 8);
        for (unsigned i = 0; i < 3; ++i) {
            const auto& country = (mask & (1u << i)) ? legacyBooks[i].nation : *current[i];
            const Word group = out.u32(groups + 4 * country.id);
            require(group && out.u32(group) == out.toc(country.vtable) && out.u32(group + 24) == country.id,
                    "Manager selected national variant " + std::to_string(mask));
        }
        w.compare("Award manager variants");
    }
    std::cout << "Legacy combinations 8\n";
}

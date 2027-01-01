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
                     -0x67c8, -0x67cc, -0x6894, -0x6898}) {
        c.put32(leagues + 4 * c.u32(c.toc(cell)), empty);
    }
    const auto division = c.u32(c.toc(-0x67a0));
    c.put32(fixture + 20, c.u32(c.toc(-0x7bbc)) + division * 108);

    World w(*s);
    Cpu cpu(w.state());
    for (const auto& book : books) {
        build(w, book);
        const Word group = address(book.nation.id);
        auto entry = [&](Word offset) { return cpu.u32(cpu.u32(cpu.u32(group) + offset)); };
        w.invoke(entry(12), {group, today});
        if (entry(16) != 0x10444550) w.invoke(entry(16), {group, fixture, 0});
        w.invoke(entry(20), {group});
        if (entry(24) != 0x10000700) w.invoke(entry(24), {group, 0});
    }
    w.compare("National award callbacks");
    std::cout << "National award calls " << w.checked_calls() << " across " << owner::entries.size() << " entries\n";
}

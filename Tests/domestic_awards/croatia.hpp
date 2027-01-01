// The 3.89 rules use a national second division. Use empty standings
// so the real selectors run without crediting players in other leagues.
void croatianSeason(const State& base, bool national) {
    auto s = clone(base);
    Cpu c(*s);
    const Word date = c.toc(-0x7b80), tables = c.u32(c.toc(-0x7b5c));
    constexpr Word empty = world_scratch + 0x5200, stats = world_scratch + 0x5600;
    c.put16(date, 150);
    c.put16(date + 2, 2000);
    c.put8(date + 4, 0);
    c.put8(empty + 67, 2);
    c.put32(empty + 8, stats);
    for (int offset : {-0x6a40, -0x6a20, -0x6a44, -0x6a48}) {
        const Word division = c.u32(c.toc(offset));
        require(division != Word(-1), "Croatian competition key");
        c.put32(tables + 4 * division, empty);
    }
    World w(*s);
    const Word size = build(w, {owner::croatia, owner::croatiaAwards});
    require(size == (national ? 6 : 9), "Croatian award count");
    const Word group = address(owner::croatia.id);
    w.invoke_with(0x106aed10, {group, date}, {}, [&](State& state, auto execute) {
        PrizeReads reads(Cpu(state).u32(group + 4));
        Scope<MemoryObserver> probe(state.memory.date_observer, &reads);
        auto value = execute();
        std::vector<Word> expected{1, 2, 4, 5};
        if (!national) expected.insert(expected.end(), {7, 8});
        require(reads.slots == expected, "Croatian annual selections");
        return value;
    });
    // A deliberately unrelated candidate reaches the last comparison
    // even if the national edition registered just six pointer slots.
    const Word candidate = Cpu(w.state()).u32(Cpu(w.state()).u32(group + 4) + 4);
    w.invoke_with(0x106aef00, {group, candidate}, {}, [&](State& state, auto execute) {
        PrizeReads reads(Cpu(state).u32(group + 4));
        Scope<MemoryObserver> probe(state.memory.date_observer, &reads);
        auto value = execute();
        require(reads.slots == std::vector<Word>{0, 3, 6}, "Croatian team lookup");
        return value;
    });
    w.compare("Croatian awards");
    std::cout << "Croatian slots " << size << ", annual selections " << size / 3 * 2 << '\n';
}

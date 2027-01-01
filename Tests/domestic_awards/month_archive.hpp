// Serialize through the production and original group writers. An old
// career has a zero presence byte. A corrected one stores the standard
// MONTH_RATINGS payload, which the original loader must also consume.
void monthArchive(const State& base, const owner::Country& country, bool legacy) {
    using namespace cm::aot::zipdir;
    constexpr Word writer = world_scratch + 0x10000, reader = writer + Member::bytes;
    const Word group = address(country.id), restored = world_scratch + 0x7000;
    auto s = clone(base);
    map_world_scratch(*s, writer, 2 * Member::bytes);
    Cpu c(*s);
    const Word table = c.u32(group + 12), count = c.u32(table + 4);
    const Word month = c.u8(table + 12), year = c.u16(table + 14);
    const Word header = country.id == owner::poland.id ? 1533 : 2687;
    const Word size = header + (legacy ? 0 : 7 + count * 12);
    c.put32(c.toc(-0x7b74), 0x3e046);
    c.put8(c.toc(-0x7bac), 1);
    if (legacy) c.put32(group + 12, 0);
    c.put8(writer + Member::format, rules::compressed);
    c.put8(writer + Member::mode, 1);
    c.put32(writer + Member::members, 1);
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    c.put32(Member{reader}.entry(0) + Directory::length, size);
    auto save = [&](bool original) {
        auto state = clone(*s);
        Cpu cpu(*state);
        month_award_diagnostics(*state).original = original;
        month_ratings_diagnostics(*state).original = original;
        state->budget = state->executed + 10'000'000;
        // A second write flushes the final run of the first group.
        for (Word pass : {1, 2}) {
            cpu.set({{3, group}, {4, writer}});
            cpu.set_lr(return_sentinel);
            state->pc = 0x10446c10;
            if (original) nation_awards_run_original(*state, state->pc);
            else run_until(*state, return_sentinel);
            require(state->pc == return_sentinel && cpu.sp() == c.sp() &&
                    cpu.u32(writer + Member::position) == size * pass, "Group writer width");
        }
        const Word n = cpu.u32(writer + Member::buffered);
        require(n && n < 2 * size, "Compressed group bytes");
        return state->memory.copy_out(writer + Member::out, n);
    };
    const auto bytes = save(false);
    require(bytes == save(true), "Original and C++ group writers");
    s->memory.copy_in(reader + Member::in, bytes);
    c.put32(reader + Member::available, bytes.size());
    // Only a missing table should take its date from the live world.
    c.put16(c.toc(-0x7b80), 14); // January 15
    c.put16(c.toc(-0x7b80) + 2, 2006);
    const auto check = [&](State& state, bool original) {
        Cpu out(state);
        require(out.u8(out.toc(-0x7bac)) && out.u32(reader + Member::position) == size &&
                out.u16(restored + 8) == c.u16(group + 8),
                "Group reader cursor and prizes");
        const Word loaded = out.u32(restored + 12);
        if (legacy && original) return require(!loaded, "Original group has no ratings");
        require(loaded && loaded != table && out.u32(loaded + 4) == (legacy ? 0u : count) &&
                out.u8(loaded + 12) == (legacy ? 0u : month) && out.u16(loaded + 14) == (legacy ? 2006u : year),
                "Restored month");
        if (!legacy && count)
            require(state.memory.copy_out(out.u32(loaded), 12 * count) == s->memory.copy_out(c.u32(table), 12 * count),
                    "All saved appearances and grades");
    };
    auto original = clone(*s);
    domestic_awards_diagnostics(*original).original = true;
    month_award_diagnostics(*original).original = true;
    month_ratings_diagnostics(*original).original = true;
    Cpu cpu(*original);
    // Supply the national binding normally set immediately before
    // the shared load. Run the original loader and month readers.
    for (Word field : {0, 16, 20, 24}) cpu.put32(restored + field, c.u32(group + field));
    cpu.set({{3, restored}, {4, reader}});
    cpu.set_lr(return_sentinel);
    original->pc = 0x10446b00;
    original->budget = original->executed + 10'000'000;
    nation_awards_run_original(*original, original->pc);
    require(original->pc == return_sentinel && cpu.r(3) == 1 && cpu.sp() == c.sp(), "Original reader return");
    check(*original, true);
    World world(*s, WorldRules::play);
    require(world.invoke(country.entry, {restored, reader}) == restored, "Corrected group reader");
    world.compare("Restored monthly prize group");
    check(world.state(), false);

    // Fail just the 16-byte table allocation, on both sides of the
    // presence flag and during construction without an archive.
    for (Word file : {reader, 0u}) {
        if (!file && !legacy) continue;
        auto failed = clone(*s);
        Cpu f(*failed);
        f.set({{3, restored}, {4, file}});
        f.set_lr(return_sentinel);
        failed->pc = country.entry;
        failed->budget = failed->executed + 10'000'000;
        constexpr Word attempted = world_scratch + 0x7100;
        f.put8(attempted, 0);
        Scope probe(dispatch_probe, +[](State& state) {
            if (state.pc != 0x10773520 || Cpu(state).lr() != 0x10446bc8) return false;
            Cpu cpu(state);
            require(cpu.r(3) == 16 && !cpu.u8(attempted), "Monthly table allocation once");
            cpu.put8(attempted, 1);
            cpu.set(3, 0);
            cpu.finish();
            return true;
        });
        run_until(*failed, return_sentinel);
        require(failed->pc == return_sentinel && f.r(3) == restored && f.sp() == c.sp() &&
                f.u8(attempted) && !f.u8(f.toc(-0x7bac)) && !f.u32(restored + 12) &&
                f.u32(reader + Member::position) == (file ? header : 0), "No retry or partial ratings after failure");
    }
    std::cout << "Award group " << country.id << " legacy " << legacy << " bytes " << size << '\n';
}

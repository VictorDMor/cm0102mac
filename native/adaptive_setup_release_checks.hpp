inline void compare_world_release(const char* path) {
    const auto run = [&](bool original, unsigned reset) {
        Temporary sandbox;
        TransferScene t(path, sandbox.path);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        constexpr auto entry = 0x1034dea0u;
        const auto index = setup_start::Index::find(entry);
        const auto& calls = original ? routes.original_calls : routes.returns;
        const auto before = calls[index];
        routes.entry_original[index] = original;
        constexpr int cells[]{
            -0x7420, -0x7b94, -0x7978, -0x79f0, -0x7ad4, -0x7afc, -0x7a6c, -0x7aa4,
            -0x7a7c, -0x7bb4, -0x7b40, -0x7ba0, -0x7ba4, -0x7b24, -0x7484, -0x7440, -0x742c,
            -0x7b54, -0x7a64, -0x7b20, -0x7a48, -0x62e0, -0x7b48, -0x7b4c, -0x7b3c, -0x7424,
            -0x7a60, -0x7a54, -0x7b1c, -0x7bf0, -0x7a98, -0x7b34, -0x7b7c, -0x7ab8, -0x7b9c,
            -0x7984, -0x765c, -0x7458, -0x7454, -0x7b28, -0x7428, -0x7444, -0x7aac, -0x7570, -0x7580};
        unsigned present{};
        for (auto key : cells) present += bool(c.u32(c.toc(key)));
        require(present == 42, "World release must exercise resident services");
        using Heap = std::tuple<decltype(t.s.allocated), decltype(t.s.available), unsigned, int>;
        std::vector<Heap> heaps;
        std::vector<std::uint8_t> bytes;
        for (unsigned turn = 0; turn < 2; ++turn) {
            require(t.invoke(entry, {reset}) == 1 && calls[index] == before + turn + 1, "World cleanup route");
            require(!t.s.memory_error, "World cleanup heap error");
            heaps.emplace_back(t.s.allocated, t.s.available, t.s.heap_end, t.s.memory_error);
            for (auto key : cells) require(!c.u32(c.toc(key)), "World service retained");
            const auto today = c.toc(-0x7b80);
            require(c.u16(today + 2) == 2001 && !c.u8(c.toc(-0x63c0)) &&
                        !c.u8(c.toc(-0x79e4)) && !c.u8(c.toc(-0x79ec)), "World date and started flags");
            const auto append = [&](unsigned at, unsigned size) {
                const auto part = t.s.memory.copy_out(at, size);
                bytes.insert(bytes.end(), part.begin(), part.end());
            };
            append(today, 5);
            append(t.manager, 0x2c60);
            const auto rng = random_state(t.s);
            bytes.insert(bytes.end(), rng.begin(), rng.end());
        }
        require(heaps[0] == heaps[1], "Second release changed heap");
        return std::pair{std::move(bytes), std::move(heaps)};
    };
    for (auto reset : {0u, 1u}) {
        const auto reference = run(true, reset);
        require(reference == run(false, reset), "Double cleanup state");
    }
    std::cout << "Released 42 world services twice with and without a screen reset\n";
}

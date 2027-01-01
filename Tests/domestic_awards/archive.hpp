// A Norway group carries five annual awards and two weekly teams.
// The two intervening pairs depend on the save version. Give each team
// a distinct head and tail, and place a real monthly rating after them.
// These are artificial records in a compressed memory member.
void norwegianArchive(const State& base, int version, bool leagueCapture) {
    using namespace cm::aot::zipdir;
    auto before = clone(base);
    Cpu c(*before);
    const Word revision = Word(version < 0 ? -version : version);
    const bool converted = revision >= 0x3e007 && revision < 0x3e009;
    const bool monthly = revision >= 0x3e009;
    constexpr Word file = world_scratch + 0x10000;
    map_world_scratch(*before, file, Member::bytes);
    c.put32(c.toc(-0x7b74), Word(version));
    c.put8(file + Member::format, rules::compressed);
    c.put32(file + Member::members, 1);
    Word size = 0, encoded = 0;
    const auto byte = [&](Word value) {
        if (value & 0x80) c.put8(file + Member::in + encoded++, 0x81);
        c.put8(file + Member::in + encoded++, value);
        ++size;
    };
    const auto word = [&](Word value) {
        for (int shift : {24, 16, 8, 0}) byte((value >> shift) & 0xff);
    };
    for (Word i = 0; i < 5; ++i) {
        word(i + 1);
        word(i + 11);
    }
    for (Word league = 0; league < 2; ++league) {
        for (Word i = 0; i < 588; ++i) byte(0);
        byte(3);
        word(31 + league);
        word(41 + league);
        if (converted) {
            for (Word i = 0; i < 2; ++i) {
                word(51 + i + 2 * league);
                word(61 + i + 2 * league);
            }
        } else if (monthly) {
            for (Word i = 0; i < 2; ++i) {
                word(71 + i + 2 * league);
                word(0);
                byte(3); byte(0); byte(7); byte(0xd1);
                for (Word n = 12; n < 144; ++n) byte(0);
                byte(1);
            }
        }
    }
    byte(1); // month ratings present
    word(1);
    word(27);
    word(315);
    byte(0); byte(18); byte(3); byte(19);
    byte(7); byte(7); byte(0xd1); // August 2001
    require(size == 1254 + (converted ? 32u : monthly ? 580u : 0u), "Norwegian archive width");
    c.put32(Member{file}.entry(0) + Directory::length, size);
    c.put32(file + Member::available, encoded);

    World w(*before);
    const auto group = address(owner::norway.id);
    require(w.invoke(owner::norway.entry, {group, file}) == group, "Norwegian archive constructor");
    w.compare("Norwegian version " + std::to_string(version));
    Cpu out(w.state());
    require(out.u16(group + 8) == 11 && out.u32(file + Member::position) == size, "Norwegian stream cursor");
    const auto table = out.u32(group + 12);
    require(out.u32(table + 4) == 1 && out.u32(out.u32(table)) == 27 && out.u32(out.u32(table) + 4) == 315 &&
            out.u8(table + 12) == 7 && out.u16(table + 14) == 2001, "Ratings following converted awards");
    const Word prizes = out.u32(group + 4);
    for (Word i = 0; i < 11; ++i) {
        const auto prize = out.u32(prizes + i * 4);
        const Word offset = !converted ? 0 : i >= 9 ? 4 : i >= 6 ? 2 : 0;
        require(out.u32(prize + 20) == i + offset, "Ordinals include consumed annual prizes");
        if (i < 5) {
            require(out.u32(prize + 0x28) == i + 1 && out.u32(prize + 0x2c) == i + 11, "Annual prize");
        } else if (i == 5 || i == 8) {
            require(out.u32(prize + 0x29c) == (i == 5 ? 31u : 32u) &&
                    out.u32(prize + 0x2a0) == (i == 5 ? 41u : 42u), "Team archive after annual prizes");
        } else {
            const auto ordinal = i < 8 ? i - 6 : i - 7;
            require(out.u32(prize + 32) == (monthly ? 71 + ordinal : Word(-1)), "Existing or fresh calendar");
        }
    }
    if (converted) {
        require(out.u32(out.u32(prizes + 36) + 20) == 13 && out.u32(out.u32(prizes + 40) + 20) == 14,
                "The second pair would name slots past the eleven-item array");
    }
    if (leagueCapture) norwegianNews(w.state(), converted);
    std::cout << "Norway " << version << " read " << size << ", last ordinal "
              << out.u32(out.u32(prizes + 40) + 20) << '\n';
}

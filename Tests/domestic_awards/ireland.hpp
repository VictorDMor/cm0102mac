// The recording has no Irish season. Use two different active league
// tables, with their actual clubs and managers, as the two sources.
// Keep the keys of both Irish prizes and run the full May 1 callback.
void irishManagers(const State& base, bool legacy) {
    auto s = clone(base);
    Cpu c(*s);
    constexpr Word group = address(owner::ireland.id);
    const Word date = c.toc(-0x7b80);
    if (legacy) c.put32(c.toc(-0x70f0), Word(-1));
    c.put16(date, 120);
    c.put16(date + 2, 2002);
    c.put8(date + 4, 0);
    const Word count = c.u32(c.toc(-0x7be4)), records = c.u32(c.toc(-0x7b48));
    const Word index = c.u32(records + 12), comps = c.u32(c.toc(-0x7b5c));
    c.put32(c.u32(c.u32(c.toc(-0x7bb4)) + 8) + 4 * owner::ireland.id, group);
    std::array<std::array<Word, 3>, 2> expected{};
    for (Word i = 0; i < 2; ++i) {
        const Word division = 7 + i, league = c.u32(comps + 4 * division);
        // These synthetic standings cover managers. Leave the player
        // statistics empty so unrelated player awards do not open
        // pre-existing scouting reports in the isolated history folder.
        const Word stats = c.u32(league + 8);
        c.put32(stats + 0x1c, 0);
        c.put32(stats + 0x20, 0);
        c.put32(stats + 0x24, 0);
        c.put32(c.toc(i ? -0x69b4 : -0x69b0), division);
        Word number = 0;
        for (Word j = 0; j < c.u16(league + 62); ++j) {
            const Word team = c.u32(c.u32(league + 176) + 68 * j), coach = c.u32(team + 144);
            if (!coach) continue;
            const Word id = c.u32(coach), profile = c.u32(coach + 28);
            require(profile && id < count && c.u32(coach + 36) == team, "Contender in division");
            const Word item = id < count - 16 ? c.u32(profile) : c.u32(c.toc(-0x79f4)) + id - (count - 16);
            const Word row = c.u32(records + 8) + 220 * item;
            c.put32(row + 140, id);
            c.put16(row + 148, 38);
            c.put32(row + 196, 1000 - 10 * number);
            c.put32(row + 204, c.u32(c.u32(team + 44) + 104));
            c.put32(row + 216, 0);
            c.put16(coach + 76, 1);
            c.put16(coach + 78, 2001);
            c.put32(index + id * 8, Word(-1));
            c.put32(index + 8 * id + 4, Word(-1));
            if (number < 3) expected[i][number] = c.u32(team);
            ++number;
        }
        require(number >= 3, "At least three eligible managers");
    }

    // The full annual callback takes about 67 million instructions
    // with the profile enabled, including both league-wide selections.
    World w(*s, 80'000'000);
    if (legacy) build(w, legacyBooks[2]);
    else build(w, {owner::ireland, owner::irelandAwards});
    Cpu out(w.state());
    const Word array = out.u32(group + 4);
    for (Word i = 0; i < 2; ++i) {
        const Word award = out.u32(array + 4 * ((legacy ? 8 : 9) + 7 * i));
        require(out.u32(out.u32(award + 12)) == 7 + i && out.u32(out.u32(award + 8)) == 263 - i,
                "Irish manager prize bound to own division");
    }
    AwardHistory files;
    files.invoke(w, legacy ? 0x106b3b60 : 0x106b0ab0, {group, date});
    w.compare("Irish season awards");
    require(files.size() == 360 && files.size(AwardHistory::annual) == 160, "Two three-place awards");
    require(expected[0][0] == 3384 && expected[1][0] == 3383, "Different leaders in the recording");
    std::array<Word, 2> podiums{};
    for (Word offset = 0; offset < files.size(); offset += 60) {
        const Word title = files.word(offset + 16);
        if (title != 262 && title != 263) continue;
        const Word division = 263 - title, rank = files.word(offset + 28);
        require(rank >= 1 && rank <= 3 && files.word(offset + 8) == expected[legacy ? 0 : division][rank - 1],
                "Irish division and manager podium");
        podiums[division] |= 1u << (rank - 1);
    }
    require(podiums[0] == 7 && podiums[1] == 7, "Both Irish manager podiums");
    std::cout << "Ireland legacy " << legacy << ", first clubs " << expected[0][0] << " "
              << expected[legacy ? 0 : 1][0] << ", annual bytes " << files.size(AwardHistory::annual) << '\n';
}

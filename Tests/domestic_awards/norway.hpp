// NEWS looks up the physical award pointer by the number saved in the
// message. A converted calendar has a gap between those two numbers.
void norwegianNews(const State& loaded, bool converted) {
    auto base = clone(loaded);
    Cpu c(*base);
    const Word group = address(owner::norway.id), array = c.u32(group + 4), table = c.u32(group + 12);
    const Word key = 114, staff = c.u32(c.toc(-0x7be0)), player = staff + 112 * key, club = c.u32(player + 36);
    const Word competition = c.u32(c.u32(club + 48));
    require(competition == 315, "Norwegian top division in league capture");
    if (!c.u32(table + 4)) {
        c.put32(table, world_scratch + 0x2080);
        c.put32(table + 4, 1);
        c.put32(table + 8, 1);
        c.put16(c.u32(table) + 8, 18);
        c.put8(c.u32(table) + 10, 3);
        c.put8(c.u32(table) + 11, 19);
    }
    const Word prize = c.u32(array + 7 * 4), title = c.u32(prize + 8), row = c.u32(table);
    const Word index = c.u32(c.u32(c.toc(-0x7b48)) + 12) + key * 8;
    c.put32(index, Word(-1));
    c.put32(index + 4, Word(-1));
    c.put32(row, key);
    c.put32(row + 4, competition);
    c.put8(table + 12, c.u8(prize + 0x28));
    c.put16(table + 14, c.u16(prize + 0x2a));
    const Word manager = staff + 112 * (c.u32(c.toc(-0x7be4)) - 1);
    const Word news = c.u32(c.toc(-0x7bf0)), inbox = c.u32(news + 8) + 15 * 12;
    const Word item = c.u32(news) + 0xe4 * c.u32(inbox + 4), unread = c.u32(inbox + 8);
    c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
    c.put32(manager + 36, club);
    c.put32(c.u32(c.u32(c.toc(-0x7bb4)) + 8) + owner::norway.id * 4, group);
    constexpr Word empty = world_scratch + 0x2100;
    c.put8(empty + 67, 2);
    for (Word league : {315, 316}) c.put32(c.u32(c.toc(-0x7b5c)) + 4 * league, empty);

    World world(*base);
    AwardHistory history;
    history.invoke(world, 0x104479c0, {group});
    world.compare("Norway monthly publication");
    Cpu published(world.state());
    const Word ordinal = converted ? 9 : 7;
    require(published.u32(title) == 237 && history.size() == 60 && history.word(16) == 237,
            "Top division player award in staff history");
    require(published.u32(inbox + 8) == unread + 1 && published.u32(item) == 27 &&
            published.u32(item + 8) == 15 && published.u32(item + 12) == ordinal && published.u32(item + 16) == key,
            "Stored Norway news reference");

    using Display = DeterministicWorld<month_award::entries, month_award_diagnostics, RandomDraws::compare>;
    const auto verifyLinks = [&](Word messageIndex) {
        auto copy = clone(world.state());
        if (messageIndex != ordinal) Cpu(*copy).put32(item + 12, messageIndex);
        Display display(*copy);
        Cpu out(display.state());
        const auto shown = out.u32(out.u32(array + messageIndex * 4) + 8);
        require(out.u32(shown) == (messageIndex == 9 ? 238u : 237u), "Norway award reference in array");
        for (Word detail : {0, 1}) {
            const Word doc = world_scratch + 0x2200 + detail * 8;
            const auto ok = display.invoke_with(0x102be040, {item, manager, doc, detail, 1}, {},
                                                [](State&, auto call) { return call(); }, {0x10443290, 1});
            require(ok == 1 && out.u32(doc) && out.u8(out.u32(doc)), "Rendered Norway news");
            const record_list::List list{out.u32(doc + 4)};
            Word links = 0;
            for (Word node = out.u32(list.first()); node; node = out.u32(record_list::Node{node}.successor())) {
                const linked_text::Link link{out.u32(node)};
                if (out.u32(link.kind()) == 2004) {
                    require(out.u32(link.id()) == shown, "Norwegian prize link");
                    ++links;
                }
            }
            require(links == 2, "Long and short Norway prize links");
        }
        display.compare("Norwegian linked headline and article");
        std::cout << "Norway archive " << history.word(16) << ", news index " << messageIndex
                  << ", links " << out.u32(shown) << '\n';
    };
    verifyLinks(ordinal);
    if (converted) verifyLinks(7); // Change only the index in the disposable message.
}

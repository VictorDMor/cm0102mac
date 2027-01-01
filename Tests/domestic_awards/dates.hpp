// Observe only the group's own award pointers. The calendar constructor,
// day comparison, selectors and common update all run through the game.
struct PrizeReads final : MemoryObserver {
    Word first;
    std::vector<Word> slots;
    explicit PrizeReads(Word array) : first(array) {}
    void mapped(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word at, const std::uint8_t*, unsigned bytes) override {
        if (at >= first && at < first + 4 * 58 && bytes == 4) slots.push_back((at - first) / 4);
    }
};

void brazilianCalendar(const State& initial, Word year, Word leapOffset) {
    constexpr Word date = world_scratch + 0x1400;
    const auto group = address(owner::brazil.id);
    World w(initial);
    for (Word day : {189, 190, 191, 348, 349, 350}) {
        std::vector<Word> expected;
        if (day == 190) {
            for (Word i = 0; i < 12; ++i)
                for (Word j = 0; j < 3; ++j) expected.push_back(11 + i * 4 + j);
        }
        if (day == 349) expected = {1, 4, 2, 3, 6, 9, 7, 8};
        w.invoke_with(0x1043be20, {group, date}, {}, [&](State& state, auto execute) {
            Cpu c(state);
            c.put16(date, day + leapOffset);
            c.put16(date + 2, year);
            PrizeReads reads(c.u32(group + 4));
            Scope<MemoryObserver> probe(state.memory.date_observer, &reads);
            const auto value = execute();
            require(reads.slots == expected, "Brazilian award order " + std::to_string(year) + "/" + std::to_string(day + leapOffset));
            return value;
        });
    }
    w.compare("Brazilian dates and their neighbours");
}

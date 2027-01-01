// The French calendar makes four selections on the same day. The pool
// reuses a 12-byte block. Only its first word is a free-list link.
struct PodiumSlots final : compat::RoutineObserver {
    static constexpr Word selector = 0x1044ec90;
    State& state;
    compat::RoutineObserver* trace;
    const bool clear;
    Word output = 0, second = 0, third = 0;
    unsigned selections = 0, returns = 0, calls = 0;

    PodiumSlots(State& s, bool control) : state(s), trace(year_ratings_diagnostics(s).observer), clear(control) {}
    void enter(const State& s, Word pc, bool original) override {
        ++calls;
        if (pc == selector) {
            guest::Cpu c(state);
            if (!selections) output = c.r(4);
            require(output && c.r(4) == output && c.r(5) == 3, "Same three-slot podium");
            if (selections++)
                require(c.u32(output + 4) == second && c.u32(output + 8) == third,
                        "Unused slots retain the preceding selection");
            if (clear && selections == 4) {
                // Test-only control. Change nothing else in any route.
                c.put32(output + 4, 0);
                c.put32(output + 8, 0);
            }
        }
        if (trace) trace->enter(s, pc, original);
    }
    void leave(State& s, Word pc, bool original, bool returned) override {
        if (pc == selector && returned) {
            guest::Cpu c(s);
            second = c.u32(output + 4);
            third = c.u32(output + 8);
            require(c.r(3) == 3 && second && third, "Full podium");
            ++returns;
        }
        if (trace) trace->leave(s, pc, original, returned);
    }
};

using CalendarWorld = DeterministicWorld<year_ratings::entries, year_ratings_diagnostics, RandomDraws::compare>;
struct Calendar : CalendarWorld {
    const bool control;
    unsigned checked = 0;
    Calendar(const State& s, bool clear) : CalendarWorld(s), control(clear) {}
    Word invoke_with(Word entry, std::initializer_list<Word> args, std::initializer_list<Word> stacked,
                     auto around, ExpectedCalls expected) {
        return CalendarWorld::invoke_with(entry, args, stacked, [&](State& s, auto call) {
            PodiumSlots slots(s, control);
            if (!control && !slots.trace) return around(s, call);
            Scope<compat::RoutineObserver> guard(year_ratings_diagnostics(s).observer, &slots);
            const auto result = around(s, call);
            require(slots.selections == 4 && slots.returns == 4, "All four elections");
            if (!checked) checked = slots.calls;
            require(checked > 4 && checked == slots.calls, "Same nested sort callbacks");
            return result;
        }, expected);
    }
};

void frenchCalendar(const State& source, bool shortSeason) {
    auto initial = clone(source);
    constexpr Word group = world_scratch, date = group + 0x100, table = group + 0x200, rows = group + 0x400;
    map_world_scratch(*initial, group, 0x10000);
    guest::Cpu c(*initial);
    c.set(2, toc);
    const auto call = [&](Word entry, std::initializer_list<Word> args) {
        unsigned reg = 3;
        for (auto value : args) c.set(reg++, value);
        initial->pc = entry;
        c.set_lr(return_sentinel);
        initial->budget = initial->executed + 20000000;
        run_until(*initial, return_sentinel);
        require(initial->pc == return_sentinel && c.r(2) == toc, "Calendar setup");
    };
    const auto people = c.u32(c.toc(-0x7be0)), human = people + 112 * (c.u32(c.toc(-0x7be4)) - 1);
    const auto manager = c.u32(c.toc(-0x7bb4)), indices = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    call(0x1043e5b0, {group, 0});
    c.put32(c.u32(manager + 8) + 9 * 4, group);
    c.put32(manager + 12, table);
    call(0x107156f0, {date, 20, 11, 2002, Word(-1)});
    require(c.u16(group + 8) == 21 && c.u16(date) == 353 && c.u16(date + 2) == 2002,
            "French awards on 20 December");
    constexpr std::array<Word, 9> ids{406, 441, 465, 116, 408, 411, 574, 609, 643};
    const auto ui = c.toc(-0x7bb0);
    require(c.u8(human + 0x6b) == 1 && c.u32(ui + 4) == human, "Captured profile");
    c.put32(human + 36, c.u32(people + 112 * ids[0] + 36));
    c.put16(ui + 0x2c58, 0);
    c.put32(table, rows);
    c.put32(table + 4, ids.size());
    c.put32(table + 8, ids.size());
    c.put16(table + 12, 190);
    // Controlled statistics for real players on a disposable copy. With
    // 20 appearances the leader by cards sorts first but needs 25 to win.
    for (Word i = 0; i < ids.size(); ++i) {
        const Word p = people + 112 * ids[i], row = rows + i * 24, attributes = c.u32(p + 20);
        const bool fewer = shortSeason && i == 3;
        require(attributes && c.u32(p + 36), "Captured club player");
        c.put32(row, ids[i]);
        c.put32(row + 4, c.u32(c.u32(p + 12) + 104));
        c.put8(row + 14, fewer ? 20 : 30);
        for (Word score : {8, 10, 12}) c.put16(row + score, fewer ? 30 : 550 - i * 60);
        c.put16(row + 20, fewer ? 20 : 10 - i);
        c.put8(attributes + 20, 10);
        c.put8(attributes + 21, 10);
        c.put16(attributes + 4, 150);
        c.put16(c.u32(p + 36) + 0x1ec, 5000);
        c.put32(indices + 8 * ids[i], Word(-1));
        c.put32(indices + 8 * ids[i] + 4, Word(-1));
    }
    const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
    const auto first = c.u32(queue) + 228 * c.u32(inbox + 4), unread = c.u32(inbox + 8);
    for (bool clear : {false, true}) {
        Calendar world(*initial, clear);
        AwardHistory disk;
        disk.invoke(world, 0x1043ee70, {group, date}, AwardHistory::Access::append, {PodiumSlots::selector, 4});
        world.compare("French elections, stories and staff records");
        guest::Cpu live(world.state());
        require(live.u32(inbox + 8) == unread + 4 && disk.size() == 720 && disk.size(AwardHistory::annual) == 320,
                "Four stories, twelve staff records and four annual records");
        using Podium = std::array<Word, 3>;
        constexpr Podium leaders{406, 441, 465};
        const auto foreign = shortSeason ? Podium{408, 411, 574} : Podium{116, 408, 411};
        const auto fourth = shortSeason ? Podium{465, 408, 411} : Podium{406, 116, 408};
        const std::array winners{leaders, foreign, leaders, clear ? leaders : fourth};
        constexpr Word prizes[]{1, 2, 4, 5}, offsets[]{32, 52, 76};
        for (Word i = 0; i < winners.size(); ++i) {
            const auto item = first + i * 228;
            require(live.u32(item) == 27 && live.u32(item + 12) == prizes[i], "French prize");
            for (Word place = 0; place < 3; ++place) {
                const auto id = winners[i][place], at = (i * 3 + place) * 60;
                require(live.u32(item + offsets[place]) == id && disk.word(i * 80 + 16 + place * 24, AwardHistory::annual) == id &&
                            disk.word(at + 16) == 44 + prizes[i] && disk.word(at + 28) == place + 1 &&
                            disk.word(at + 8) == live.u32(live.u32(people + id * 112 + 36)), "Same recorded place");
                if (i == 3) require(live.u32(indices + 8 * id + 4) == at, "Last staff record");
            }
        }
        require(live.u32(rows) == (shortSeason ? 116u : 406u), "Card ranking permutes the live rows");
        std::cout << "French calendar " << world.checked << " calls, fewer=" << shortSeason
                  << " clear=" << clear << '\n';
        world.check_corruption(first + 3 * 228 + 32);
    }
}

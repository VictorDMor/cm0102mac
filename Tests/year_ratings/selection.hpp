constexpr Word selected = fixture + 0x3400, noFilter = Word(-1), markers = fixture + 0x3500,
               types = fixture + 0x3800, cursor = fixture + 0x3950, payload = fixture + 0x3970,
               continents = fixture + 0xb000, nations = fixture + 0xc000, divisions = fixture + 0xe000;
constexpr Word countrySelector = 0x1044ec90, positionSelector = 0x1044efb0;
constexpr Word personAt(Word index) { return staff + index * 112; }
constexpr Word rowAt(Word index) { return rows + index * 24; }

struct Request {
    Word criterion = 0, count = 3, year = 2002, reset = 364, nation = noFilter, employer = noFilter,
         exclude = noFilter, domestic = noFilter, division = noFilter, age = 255, continent = noFilter,
         position = 0, list = 0;

    auto state(Word entry) const {
        auto s = input(entry);
        Cpu c(*s);
        auto cell = [&](Word delta, Word slot, Word value) {
            c.put32(toc - delta, markers + slot * 4);
            c.put32(markers + slot * 4, value);
        };
        cell(0x7520, 0, continents);
        cell(0x7b98, 1, nations);
        cell(0x6b9c, 2, 2);
        cell(0x7be0, 3, staff);
        cell(0x7b80, 4, year);
        for (Word i = 0; i < 6; ++i) c.put32(toc - 0x49c8 - i * 4, types + i * 8);
        c.put16(table + 12, reset);
        c.put32(table + 4, 6);
        c.set({{4, selected}, {5, count}});
        if (entry == countrySelector) {
            c.set({{6, nation}, {7, employer}, {8, exclude}, {9, domestic}, {10, division}});
            c.put32(stack + 0x38, 0x12340000 | criterion);
            c.put32(stack + 0x3c, 0x43210000 | age);
        } else c.set({{6, continent}, {7, position}, {8, criterion}, {9, list}});
        c.put32(cursor + 4, payload);
        c.put32(payload, personAt(0));
        constexpr Word games[]{25, 19, 14, 9, 5, 4};
        for (Word i = 0; i < 6; ++i) {
            const Word team = clubs + i * 584, row = rowAt(i), person = personAt(i);
            c.put32(row, i);
            c.put32(row + 4, 1);
            c.put8(row + 14, games[i]);
            c.put32(person, i);
            c.put32(person + 20, attributes + i * 128);
            c.put32(person + 36, team);
            c.put16(person + 92, 20 + i);
            c.put32(team + 44, nations + 296);
            c.put32(team + 48, divisions + 108);
        }
        c.put32(divisions + 108, 8);
        for (Word i : {1, 2}) {
            const auto at = nations + i * 296;
            c.put32(at + 104, i);
            c.put32(at + 116, continents + (3 - i) * 200);
            c.put32(continents + i * 200 + 8, i);
        }
        return s;
    }

    Word reply(State& s, Word target, unsigned n) const {
        Cpu c(s);
        if (target == 0x10768300) {
            require(n == 1 && criterion < 6 && c.r(3) == rows && c.r(4) == c.u32(table + 4) && c.r(5) == 24 &&
                        c.r(6) == types + criterion * 8, "Select the sort callback once");
            return 0;
        }
        if (target == 0x100db1b0) {
            require(position && c.r(3) >= staff && c.r(3) < personAt(6), "Check current position");
            return c.u32(c.r(3)) == 1 ? 0xabc00002 : 0xabc00001;
        }
        require(target == 0x10738e00 && list && c.r(3) == cursor, "Visit earlier winners");
        Word next = c.u32(cursor + 12);
        c.put32(cursor + 12, 0);
        return next;
    }
};

auto select(const Request& request, Word entry, auto setup, unsigned stops = 0) {
    const auto fn = entry == countrySelector ? owner::selectPlayers : owner::selectByPosition;
    auto s = request.state(entry);
    Cpu c(*s);
    setup(c);
    const Reply service = [&](State& s, Word target, unsigned index) { return request.reply(s, target, index); };
    auto after = suite.compare(*s, fn, {.reply = service, .repeat_unobserved = true});
    for (unsigned i = 1; i <= stops; ++i) suite.compare(*s, fn, {.reply = service, .stop_at = i});
    return after;
}

void expectSelection(const State& state, std::initializer_list<Word> ids) {
    require(state.r<4>(12) == ids.size(), "Number of qualified records");
    Word at = selected;
    for (Word index : ids) {
        require(state.memory.read<4>(at) == rowAt(index), "Selected row at " + hex_address(at));
        at += 4;
    }
}

void selectors() {
    const auto unchanged = [](Cpu&) {};
    for (Word entry : {countrySelector, positionSelector}) {
        for (Word criterion : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 255u}) {
            Request request{.criterion = criterion};
            expectSelection(*select(request, entry, unchanged, criterion < 6), {0, 1, 2});
            expectSelection(*select(request, entry, [](Cpu& c) { c.put32(selected + 8, rowAt(0)); }), {1, 2, 3});
        }
        expectSelection(*select({.count = 6}, entry, unchanged), {0, 1, 2, 3, 4});
        expectSelection(*select({.count = 0}, entry, unchanged), {});
        expectSelection(*select({.count = 0xffff}, entry, unchanged), {});
        expectSelection(*select({}, entry, [](Cpu& c) { c.put32(table + 4, 0); }), {});
    }
}

void countryFilters() {
    const auto from = [](Request r, auto setup, std::initializer_list<Word> expected) {
        expectSelection(*select(r, countrySelector, setup), expected);
    };
    const auto standard = [](Cpu&) {};
    const auto swapCounts = [](Cpu& c) {
        c.put8(rowAt(0) + 14, 19);
        c.put8(rowAt(1) + 14, 25);
    };
    from({.count = 1, .year = 2001, .reset = 360}, swapCounts, {1});
    from({.count = 1, .year = 2001, .reset = 361}, swapCounts, {0});
    from({.count = 1, .year = 2002, .reset = 361}, swapCounts, {1});
    from({.nation = 1, .employer = 1, .exclude = 2, .domestic = 1, .division = 8, .age = 21}, standard, {0, 1});
    from({.nation = 2}, standard, {});
    from({.employer = 2}, standard, {});
    from({.exclude = 1}, standard, {});
    from({.domestic = 2}, standard, {});
    from({.domestic = 1}, [](Cpu& c) { c.put32(rowAt(1) + 4, 2); }, {0, 2, 3});
    from({.division = 9}, standard, {});
    for (Request filter : {Request{.domestic = 1}, Request{.employer = 1}, Request{.division = 8}}) {
        from(filter, [](Cpu& c) {
            c.put32(personAt(0) + 36, 0);
            c.put32(clubs + 584 + 44, 0);
            c.put32(clubs + 584 + 48, 0);
        }, {2, 3, 4});
    }
    from({.age = 20}, [](Cpu& c) {
        c.put16(personAt(1) + 92, 276);
        c.put16(personAt(2) + 92, 128);
    }, {0, 1, 2});
    from({.age = 128}, standard, {});
}

void regionalFilters() {
    const auto from = [](Request r, auto setup, std::initializer_list<Word> expected, unsigned stops = 0) {
        expectSelection(*select(r, positionSelector, setup, stops), expected);
    };
    const auto standard = [](Cpu&) {};
    from({.continent = 1}, standard, {});
    from({.continent = 1}, [](Cpu& c) { c.put32(rowAt(2) + 4, Word(-1)); }, {2});
    from({.continent = 2}, standard, {0, 1, 2});
    from({.continent = 2}, [](Cpu& c) {
        c.put32(personAt(0) + 36, 0);
        c.put32(clubs + 584 + 44, 0);
        c.put32(clubs + 1168 + 44, nations + 592);
        c.put32(rowAt(3) + 4, 2);
    }, {4});
    from({.continent = 2}, [](Cpu& c) { c.put32(nations + 296 + 116, 0); }, {});
    from({.position = 1}, standard, {0, 2, 3}, 3);
    from({.position = 2}, standard, {1});
    from({.position = 1}, [](Cpu& c) { c.put32(personAt(1) + 20, 0); }, {0, 1, 2});
    from({.list = cursor}, standard, {1, 2, 3}, 4);
    from({.continent = 2, .position = 1, .list = cursor},
         [](Cpu& c) { c.put32(payload, personAt(2)); }, {0, 3, 4}, 8);
}

void selectorBoundaries() {
    for (Word entry : {countrySelector, positionSelector}) {
        const auto fn = entry == countrySelector ? owner::selectPlayers : owner::selectByPosition;
        Request request{.nation = 1, .continent = 2};
        const Reply service = [&](State& s, Word target, unsigned index) { return request.reply(s, target, index); };
        auto s = request.state(entry);
        auto changed = suite.compare(*s, fn, {.reply = service, .change = replace(rowAt(0) + 14, rowAt(1) + 4, 2)});
        expectSelection(*changed, {0, 2, 3});
        for (unsigned reg : {3, 4}) {
            auto invalid = request.state(entry);
            Cpu(*invalid).set(reg, 0xf0000000);
            suite.compare(*invalid, fn, {.reply = service, .fault = true, .repeat_unobserved = true});
        }
    }
}

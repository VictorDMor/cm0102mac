inline void compare_regions(const char* path, const std::filesystem::path& temp) {
    const auto countries = [&](bool original) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& calls = original ? routes.original_calls : routes.returns;
        const auto before = calls;
        constexpr unsigned match = 0x103559a0, compare = 0x10355c90;
        for (auto pc : {match, compare}) routes.entry_original[setup_start::Index::find(pc)] = original;
        const auto table = c.u32(c.toc(-0x7b98)), count = c.u32(c.toc(-0x7b04));
        const auto list = t.invoke(0x107735f0, {4 * (count + 2) + 128});
        require(list && count == 213 && c.u32(c.toc(-0x4e8c)) == compare, "Nationality table and ordering");
        const auto text = list + 4 * (count + 2);
        const auto country = [&](unsigned index) { return table + index * 0x128; };
        for (unsigned i = 0; i < count; ++i) {
            require(c.u32(country(i) + 0x68) == i, "Nation index");
            c.put32(list + i * 4, country(count - i - 1));
        }
        std::vector<std::uint8_t> results;
        const auto query = [&](std::string_view token, unsigned expected) {
            for (unsigned i = 0; i <= token.size(); ++i) c.put8(text + i, i == token.size() ? 0 : token[i]);
            unsigned selected = 0;
            for (unsigned i = 0; i < count; ++i) {
                const auto accepts = t.invoke(match, {country(i), text});
                require(accepts <= 1, "Region result");
                results.push_back(accepts);
                selected += accepts;
            }
            if (selected != expected)
                throw std::runtime_error("Auto setup region " + std::string(token) + " count " + std::to_string(selected));
        };
        query("", 0);
        query("ALL", count);
        query("FOOTBALL", count);
        query("europe", 0);
        query("EUROPE", 14);
        query("EASTERN_EUROPE", 3);
        query("SCANDINAVIA", 4);
        query("AMERICAS", 3);
        query("ASIA", 2);
        query("EUROPE, ASIA", 14);
        query("ASIA,EUROPE", 14);
        query("ASIA, EUROPE", 14);
        query("AMERICAS, SCANDINAVIA", 4);
        query("ASIA, AMERICAS", 3);
        query("ASIA, EASTERN_EUROPE", 3);
        query("XXEUROPE", 0);
        const auto within = [&](unsigned i, int key) { return results[count * i + c.u32(c.toc(key))]; };
        require(within(4, -0x7a10) && within(5, -0x758c) && within(6, -0x7514) &&
                within(7, -0x7b68) && within(8, -0x7650) && within(8, -0x7a24), "Region members");
        require(std::equal(results.begin() + 4 * count, results.begin() + 5 * count, results.begin() + 11 * count),
                "European group priority");
        const auto nulls = list + count * 4;
        c.put32(nulls, 0);
        c.put32(nulls + 4, 0);
        require(t.invoke(compare, {nulls, nulls + 4}) == 1 && t.invoke(compare, {nulls, list}) == 1 &&
                t.invoke(compare, {list, nulls}) == unsigned(-1) && !t.invoke(compare, {list, list}),
                "Empty nationality ordering");
        t.invoke(0x10768300, {list, count, 4, c.toc(-0x4e8c)});
        const auto comparisons = [&] {
            const auto index = setup_start::Index::find(compare);
            return calls[index] - before[index];
        };
        require(comparisons() > count, "Nationality sort skipped the comparator");
        for (unsigned i = 1; i < count; ++i)
            require(int(t.invoke(compare, {list + (i - 1) * 4, list + i * 4})) <= 0, "Nationality order");
        const auto filter = setup_start::Index::find(match);
        require(calls[filter] - before[filter] == results.size(), "Region filter route");
        if (original) std::cout << "Nationality comparisons " << comparisons() << " region checks " << results.size() << '\n';
        return std::tuple{results, comparisons(), t.records({{list, count * 4}, {table, count * 0x128}})};
    };
    const auto original = countries(true);
    require(countries(false) == original, "Region membership, sorted nations or RNG changed");
    const auto divisions = [&](bool reference, bool greece, bool australia, bool excess) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        constexpr unsigned prepare = 0x10356180, adjust = 0x10356220;
        const auto& calls = reference ? routes.original_calls : routes.returns;
        const auto before = calls;
        for (auto pc : {prepare, adjust}) routes.entry_original[setup_start::Index::find(pc)] = reference;
        const auto value = [&](int key) { return c.u32(c.toc(key)); };
        const auto nations = value(-0x7b98), table = value(-0x7be8), rows = value(-0x7b50);
        const auto clubs = rows - 2 * value(-0x7b04);
        require(rows == 2618 && clubs == 2192, "Unexpected club fixture");
        const auto field = [&](unsigned index) { return table + 0x248 * index + 0x30; };
        const auto league = [&](int key) { return value(-0x7bbc) + 0x6c * value(key); };
        const auto first = league(-0x6a0c), second = league(-0x6a10), national = league(-0x7a44);
        c.put8(nations + value(-0x7598) * 0x128 + 0x120, greece ? 2 : 0);
        c.put8(nations + value(-0x7650) * 0x128 + 0x120, australia ? 1 : 0);
        if (excess)
            for (unsigned i = 0; i < 16; ++i) c.put32(field(i), national);
        std::vector<unsigned> prior;
        for (unsigned i = 0; i < rows; ++i) prior.push_back(c.u32(field(i)));
        t.invoke(prepare, {});
        const auto visits = [&](unsigned pc) {
            auto index = setup_start::Index::find(pc);
            return calls[index] - before[index];
        };
        require(visits(prepare) == 1 && visits(adjust) == 2u * greece + australia, "Division adjustment route");
        const auto count = [&](unsigned division) {
            unsigned n = 0;
            for (unsigned i = 0; i < clubs; ++i) n += c.u32(field(i)) == division;
            return n;
        };
        if (reference) std::cout << "Division counts " << count(first) << ' ' << count(second) << ' ' << count(national) << '\n';
        unsigned changed = 0;
        for (unsigned i = 0; i < rows; ++i) {
            const auto current = c.u32(field(i));
            if (current == prior[i]) continue;
            ++changed;
            require(i < clubs, "Changed a national team");
            if (excess) require(i >= 14 && prior[i] == national && current == league(-0x7a0c), "Demotion order");
            else require((greece && (current == first || current == second)) || (australia && current == national),
                         "Changed an inactive division");
        }
        if (excess) {
            const auto previous = std::count(prior.begin(), prior.begin() + clubs, national);
            require(count(national) == 14 && changed + 14 == unsigned(previous),
                    "Excess team count");
            for (unsigned i = 0; i < 14; ++i) require(c.u32(field(i)) == national, "Changed the first fourteen clubs");
        } else {
            require(count(first) == (greece ? 14 : 10) && count(second) == (greece ? 11 : 5) &&
                    count(national) == (australia ? 14 : 6) && changed == 11u * greece + 8u * australia,
                    "Unexpected division membership");
            if (greece) require(prior[53] == second && c.u32(field(53)) == first, "Greek club movement");
        }
        return t.records({{table, rows * 0x248}, {c.toc(-0x7bb8), 128}});
    };
    for (bool greek : {false, true})
        for (bool australian : {false, true}) {
            const auto baseline = divisions(true, greek, australian, false);
            require(divisions(false, greek, australian, false) == baseline, "Division membership or RNG changed");
        }
    const auto excess = divisions(true, false, true, true);
    require(divisions(false, false, true, true) == excess, "Division overflow changed");
    std::cout << "Division sizing matched for all 2618 records, shortages and excess teams\n";
}

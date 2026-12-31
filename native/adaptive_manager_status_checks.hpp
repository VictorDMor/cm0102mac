#include "adaptive_manager_assignment_checks.hpp"

// Use disposable copies of ref-week, with synthetic manager input and
// both the setup footer and the existing career's navigation controls.
inline void compare_manager_list(const char* path, const std::filesystem::path& temp) {
    enum class Case { empty, present, away, holiday, protectedAway, protectedHoliday, two, inGame };
    const auto run = [&](bool original, Case test) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        constexpr unsigned entries[] = {0x10338a90, 0x10338b40, 0x10339690, 0x103554f0, 0x103556e0};
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        const bool inGame = test == Case::inGame;
        const bool two = test == Case::two;
        const bool away = test == Case::away || test == Case::protectedAway || two || inGame;
        const bool holiday = test == Case::holiday || test == Case::protectedHoliday;
        const bool password = test == Case::protectedAway || test == Case::protectedHoliday;
        if (!inGame) c.put8(c.toc(-0x745c), 0);
        const auto humans = c.u32(c.toc(-0x7a54));
        const auto stored = t.invoke(0x10148eb0, {humans, t.instance});
        require(stored && c.u8(t.instance + 0x6b) == 1, "Manager list human");
        const auto human = stored - 0x9a01;
        for (unsigned i = 0; i < 100; ++i) c.put8(stored + i, 0);
        if (password) c.put16(stored, 0x4100);
        c.put8(human + 0x9984, away);
        c.put8(human + 0x9a65, holiday);
        c.put32(humans + 8, holiday);
        c.put32(humans + 12, away);
        const auto free = t.invoke(0x103554f0, {});
        require(free && !c.u8(free + 0x6b), "No free manager slot");
        if (test == Case::empty) c.put8(t.instance + 0x6b, 5);
        if (away || test == Case::empty) c.put32(t.manager + 4, 0);
        if (two) {
            t.invoke(0x10339920, {});
            require(c.u32(t.manager + 4) == free && c.u8(free + 0x6b) == 5 &&
                    t.invoke(0x103556e0, {0}) == 1, "Reserved manager counted too early");
            c.put8(free + 0x6b, 1);
            c.put16(c.u32(free + 0x28), 0x4100);
            c.put16(c.u32(free + 0x2c), 0x4200);
        }
        const unsigned total = test == Case::empty ? 0 : two ? 2 : 1;
        require(t.invoke(0x103556e0, {0}) == total, "Human list count");
        t.invoke(0x10338a90, {});
        require(t.builder() == 0x10338b40, "Manager list opener");
        for (unsigned i = 0; i < 5; ++i) require(!t.value(i), "Manager history not cleared");
        t.rebuild({800, 600});
        const auto row = t.find(24);
        require(t.value(0) == total && t.value(1) == 15 && t.value(2) == holiday &&
                t.value(3) == away && t.value(4) == away, "Manager history counts");
        const bool canContinue = !inGame && !holiday && !password;
        require((t.find(25) >= 0) == canContinue, "Manager list footer");
        if (test == Case::present) {
            const auto club = t.find(2005);
            require(club >= 0 && c.u32(t.control(club) + 0x48) == t.managed, "Active manager club link");
        }
        std::vector<std::vector<std::uint8_t>> pages{t.meanings(), t.records({{t.instance, 0x70},
            {free, 0x70}, {human + 0x9984, 0xe2}, {humans, 16}, {t.manager, 0x58}})};
        if (away || holiday) {
            require(row >= 0 && c.u32(t.control(row) + 0x48) == t.instance, "Missing resume link");
            for (unsigned i = 0; i < 5; ++i) {
                const auto old = t.value(i);
                t.set_value(i, old + 1);
                require(t.invoke(0x10339690, {unsigned(row)}) == unsigned(-11) && t.builder() == 0x10338b40,
                        "Stale manager row opened a dialog");
                t.set_value(i, old);
            }
            require(t.invoke(0x10339690, {unsigned(row)}) == unsigned(-4) &&
                    t.builder() == (password ? 0x1033c330u : 0x1033c970u) && t.value(0) == t.instance,
                    "Wrong manager control destination");
            t.rebuild({800, 600});
            pages.push_back(t.meanings());
        } else if (test == Case::empty) {
            c.put16(t.manager + 0x25819e, 0xfffe);
            const auto rc = t.invoke(0x10339690, {unsigned(-1)});
            require(!rc, "Empty manager list");
        } else {
            require(row < 0 && t.find(25) >= 0, "Unexpected resume control");
            require(t.invoke(0x10339690, {unsigned(t.find(25))}) == unsigned(-5), "Leave manager list");
        }
        pages.push_back(t.records({{t.instance, 0x70}, {free, 0x70}, {human + 0x9984, 0xe2}, {humans, 16}}));
        // Menu construction also queries free slots. Opening a dialog
        // rebuilds the menu, and creating a second human reserves a slot.
        const bool dialog = away || holiday;
        const unsigned expected[] = {1, 1, dialog ? 6u : 1u, 2u + dialog + two, (dialog ? 13u : 6u) + two};
        for (unsigned i = 0; i < std::size(entries); ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + expected[i], "Manager list route count");
        }
        return pages;
    };
    for (auto test : {Case::empty, Case::present, Case::away, Case::holiday, Case::protectedAway, Case::protectedHoliday,
                      Case::two, Case::inGame}) {
        const auto original = run(true, test);
        require(run(false, test) == original, "Manager list controls, records or commands changed");
    }
    std::cout << "Manager list matched for empty, active, away, holiday and two human managers\n";
}

// The independent layout check uses the capture's one human manager.
void manager_status_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    compare_manager_assignment(path, temp.path);
    compare_manager_list(path, temp.path);
    paged_screen_fixture(path, "Manager status", 0x10338b40, ScreenRect{110, 145, 780, 535}, false, {
        {"one manager", [](TransferScene& t) { t.invoke(0x10338a90, {}); }},
    }, [](TransferScene& t) {
        const auto instance = t.c.u32(t.manager + 4); t.c.put32(t.manager + 4, 0);
        require(!adaptive_screen_available(t.s, 0x10338b40), "Manager status gate accepted a missing instance");
        t.c.put32(t.manager + 4, instance);
    });
}

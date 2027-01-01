// New Game setup screens (SETUP.CPP): Select Start Season (builder 0x103373a0) and Network Play (0x10337890), Enter Name (0x10339b80),
// Select Nationality (0x1033a780), Select Team (0x1033b370) and Enter Password (0x1033c330, the text entry dialog), plus Game
// Settings (0x1033d030, a modal built into the current group's page). Each builder is run on a disposable copy of an existing capture
// as the screen manager runs it (clear, builder, refresh of every grid) at six canvases, with New Screens off and on. The adaptive run
// must keep every control, text, style, command, record and RNG draw and only move them: the bounded centered panels, the equal
// compact footer buttons right-aligned to the panel, and for the lists as many rows as the canvas holds. Mutants of each geometric
// promise must be refused by the same checker; the gate must refuse a modal group and a network session. Needs TransferScene
// (adaptive_transfer_status_checks.hpp) and require_rejected (adaptive_paged_checks.hpp).
enum class SetupKind { choices, name_entry, list };
struct SetupCase {
    const char* name;
    unsigned builder;
    SetupKind kind;
    std::vector<unsigned> values;                  // history values 0, 1, ... the builder reads
    std::function<void(TransferScene&)> prepare;   // game data the case fabricates before the builder runs
    unsigned columns = 0;                          // the table's columns (lists)
    bool declines = false;                         // the layout keeps the classic geometry on adaptive canvases
};
struct SetupShape {
    int body = -1, footer = -1, fields[4]{-1, -1, -1, -1};
    ScreenRect classic_body{};
    unsigned used = 0;                // rows the cells occupy (choices)
    std::vector<unsigned> cells;      // controls of the body, in control order
    std::vector<unsigned> footer_buttons;
};

// Marks `count` entries of the sorted list Select Start Season reads (0x10192f30) as selectable seasons with distinct years;
// the game's count of them follows.
inline void setup_seasons(TransferScene& t, unsigned count) {
    auto& c = t.c;
    const auto order = t.invoke(0x10192f30, {1}), base = c.toc(-0x7b44);
    unsigned made = 0;
    for (unsigned i = 0; i < 34 && made < count; ++i) {
        const auto entry = base + c.u8(order + i) * 0x4c;
        if (!c.u32(entry)) continue;
        c.put8(c.u32(entry) + 0x120, c.u8(c.u32(entry) + 0x120) | 2);
        c.put16(entry + 0x2e, 2002 + 3 * made);
        ++made;
    }
    require(made == count, "Select Start Season fixture has too few season slots");
    c.put32(c.toc(-0x62b4), count);
}

inline SetupShape setup_shape(TransferScene& t, const SetupCase& scenario, GuiCanvas size) {
    SetupShape r;
    auto& c = t.c;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto box = t.rect(t.grid(i));
        const auto columns = c.u8(t.grid(i) + 0xbb0), rows = c.u8(t.grid(i) + 0xbb1);
        const bool footer = columns == 2 && rows == 1 && (box == ScreenRect{100, 555, 790, 590} || box.bottom == size.height - 10);
        if (footer && box.left >= 100) { r.footer = int(i); continue; }
        switch (scenario.kind) {
        case SetupKind::choices:
            if (box == ScreenRect{110, 145, 780, 535} && (columns == 2 || columns == 3)) { r.body = int(i); r.classic_body = box; }
            break;
        case SetupKind::name_entry:
            if (box.left == 150 && box.right == 740 && box.height() == 60 && columns == 3 && rows == 1 && (box.top - 217) % 62 == 0)
                r.fields[(box.top - 217) / 62] = int(i);
            break;
        case SetupKind::list:
            if ((box == ScreenRect{110, 145, 780, 535} || box == ScreenRect{110, 170, 780, 535}) && columns == scenario.columns) { r.body = int(i); r.classic_body = box; }
            break;
        }
    }
    for (unsigned i = 0; i < t.controls(); ++i) {
        const int owner = c.i16(t.control(i) + 0x72);
        if (owner == r.footer && owner >= 0) r.footer_buttons.push_back(i);
        else if (owner == r.body && owner >= 0) {
            r.cells.push_back(i);
            r.used = std::max<unsigned>(r.used, c.u32(t.control(i) + 0x24) + 1);
        }
    }
    return r;
}

// The footer's two buttons (the kit's row): equal, flush with the footer rectangle `expected`.
inline void verify_setup_footer(TransferScene& t, const SetupShape& shape, ScreenRect expected, const std::string& name) {
    const auto footer = t.rect(t.grid(unsigned(shape.footer)));
    require(footer == expected, (name + ": footer is not compact at the panel's right edge: " + std::to_string(footer.left) + "," + std::to_string(footer.top) + "," + std::to_string(footer.right) + "," + std::to_string(footer.bottom) + " expected " + std::to_string(expected.left) + "," + std::to_string(expected.top) + "," + std::to_string(expected.right) + "," + std::to_string(expected.bottom)).c_str());
    require(shape.footer_buttons.size() == 2, (name + ": footer lost a button").c_str());
    std::vector<ScreenRect> cells;
    for (const auto i : shape.footer_buttons) cells.push_back(t.rect(t.control(i) + 0x10));
    for (const auto& b : cells)
        require(b.left >= footer.left && b.right <= footer.right && b.top == footer.top && b.bottom == footer.bottom && b.width() >= 100,
                (name + ": footer button outside its footer or too small").c_str());
    require(std::abs(cells[0].width() - cells[1].width()) <= 1 && cells[0].right <= cells[1].left &&
            cells[0].left == footer.left && cells[1].right == footer.right, (name + ": footer buttons unequal, overlapping or not flush").c_str());
}

inline void verify_setup_choices(TransferScene& t, GuiCanvas size, const SetupShape& shape, const std::string& name) {
    auto& c = t.c;
    const ScreenLayout shell{size};
    auto avail = shell.content(); avail.bottom -= 10;
    const int width = std::min(1120, avail.width());
    const auto grid = t.grid(unsigned(shape.body));
    const auto panel = t.rect(grid);
    const unsigned columns = c.u8(grid + 0xbb0);
    require(panel != shape.classic_body && panel.width() == width && panel.left == avail.left + (avail.width() - width) / 2,
            (name + ": panel is not bounded and centered (layout did not run?)").c_str());
    require(panel.top >= avail.top && panel.bottom <= avail.bottom && std::abs((panel.top - avail.top) - (avail.bottom - panel.bottom)) <= 1,
            (name + ": panel is not vertically centered in the content area").c_str());
    require(c.u8(grid + 0xbb1) == shape.used, (name + ": the grid keeps unused rows").c_str());
    std::vector<ScreenRect> boxes;
    for (const auto i : shape.cells) boxes.push_back(t.rect(t.control(i) + 0x10));
    const int cell_width = (panel.width() - 10 * int(columns - 1)) / int(columns);
    int height = 0;
    for (std::size_t k = 0; k < boxes.size(); ++k) {
        const auto& b = boxes[k];
        require(b.left >= panel.left && b.right <= panel.right && b.top >= panel.top && b.bottom <= panel.bottom,
                (name + ": a choice escaped its panel").c_str());
        require(std::abs(b.width() - cell_width) <= 1 && b.width() >= 200 && b.height() >= 44 && b.height() <= 66,
                (name + ": a choice is not an equal column cell of readable size (" + std::to_string(b.width()) + "x" + std::to_string(b.height()) + " expected width " + std::to_string(cell_width) + " canvas " + std::to_string(size.width) + "x" + std::to_string(size.height) + ")").c_str());
        if (!height) height = b.height();
        require(std::abs(b.height() - height) <= 1, (name + ": choices of unequal height").c_str());
        const int column = int(c.u32(t.control(shape.cells[k]) + 0x20)), row = int(c.u32(t.control(shape.cells[k]) + 0x24));
        require(std::abs(b.left - (panel.left + column * (cell_width + 10))) <= 2 && std::abs(b.top - (panel.top + row * (height + 8))) <= 2 + row,
                (name + ": a choice is not at its cell of the panel").c_str());
        for (std::size_t j = 0; j < k; ++j) {
            const auto& o = boxes[j];
            require(b.right <= o.left || o.right <= b.left || b.bottom <= o.top || o.bottom <= b.top, (name + ": choices overlap").c_str());
            const auto bc = c.u32(t.control(shape.cells[k]) + 0x20), br = c.u32(t.control(shape.cells[k]) + 0x24);
            const auto oc = c.u32(t.control(shape.cells[j]) + 0x20), orow = c.u32(t.control(shape.cells[j]) + 0x24);
            if (bc == oc) require(b.left == o.left && b.right == o.right, (name + ": a column is not aligned").c_str());
            if (br == orow) require(b.top == o.top && b.bottom == o.bottom, (name + ": a row is not aligned").c_str());
            if (bc == oc + 1 && br == orow) require(b.left - o.right >= 9 && b.left - o.right <= 11, (name + ": column gap").c_str());
            if (bc == oc && br == orow + 1) require(b.top - o.bottom >= 7 && b.top - o.bottom <= 9, (name + ": row gap").c_str());
        }
    }
    verify_setup_footer(t, shape, {panel.right - 2 * ui::button_width(0), size.height - 45, panel.right, size.height - 10}, name);
}

inline void verify_setup_name(TransferScene& t, GuiCanvas size, const SetupShape& shape, const std::string& name) {
    const ScreenLayout shell{size};
    auto avail = shell.content();
    const int width = std::min(800, avail.width());
    const int left = avail.left + (avail.width() - width) / 2, block = 4 * 52 + 3 * 10 + 10 + 35;
    const int top = avail.top + std::max(0, (avail.height() - block) / 3);
    for (unsigned row = 0; row < 4; ++row) {
        const auto box = t.rect(t.grid(unsigned(shape.fields[row])));
        require(box == ScreenRect{left, top + int(row) * 62, left + width, top + int(row) * 62 + 52},
                (name + ": field row " + std::to_string(row) + " is not in the bounded centered column (layout did not run?)").c_str());
    }
    verify_setup_footer(t, shape, {left + width - 2 * ui::button_width(0), top + 4 * 52 + 3 * 10 + 10, left + width, top + 4 * 52 + 3 * 10 + 10 + 35}, name);
}

inline void verify_setup_list(TransferScene& t, GuiCanvas size, const SetupShape& shape, const SetupCase& scenario, unsigned original_rows,
                              const std::string& name) {
    auto& c = t.c;
    const ScreenLayout shell{size};
    auto avail = shell.content(shape.classic_body.top);
    const int width = std::min(scenario.columns == 4 ? 1120 : 1400, avail.width());
    const auto grid = t.grid(unsigned(shape.body));
    const auto table = t.rect(grid);
    require(table.width() == width && table.left == avail.left + (avail.width() - width) / 2 && table.top == shape.classic_body.top,
            (name + ": table is not bounded and centered (layout did not run?)").c_str());
    const int limit = std::max(shape.classic_body.height(), 30 * 21 + 16);
    require(table.bottom == std::min(shell.footer().top - 10, table.top + limit) || table.height() == limit,
            (name + ": table does not use the canvas height up to thirty rows").c_str());
    const int rows = std::clamp((table.height() - 16) / 21, int(original_rows), 30);
    require(c.u8(grid + 0xbb1) == rows, (name + ": visible rows do not follow the canvas").c_str());
    // The menu above the table keeps its side of it.
    const int menu = std::clamp(width / 6, 125, 165);
    unsigned menus = 0;
    for (unsigned i = 0; i < t.controls(); ++i) {
        if (c.i16(t.control(i) + 0x72) >= 0) continue;
        const auto b = t.rect(t.control(i) + 0x10);
        if (b == ScreenRect{table.left, 145, table.left + menu, 165} || b == ScreenRect{table.right - menu, 145, table.right, 165}) ++menus;
    }
    require(menus == (scenario.columns == 4 ? 1u : t.value(0) && c.u32(c.toc(-0x62b4)) > 1 ? 1u : 0u),
            (name + ": the menu above the table is not at its edge").c_str());
    // Cells that fall inside the visible table are inside it.
    for (const auto i : shape.cells) {
        const auto b = t.rect(t.control(i) + 0x10);
        if (b.width() <= 0 || b.top < table.top) continue;
        require(b.left >= table.left && b.right <= table.right, (name + ": a name escaped the table").c_str());
    }
    verify_setup_footer(t, shape, {table.right - 2 * ui::button_width(0), size.height - 45, table.right, size.height - 10}, name);
}

// Exercise the two owners against the same cleared canvas, without launching
// world creation. Feed a real generated control back to each click handler.
inline void compare_start_seasons(TransferScene& t) {
    auto& c = t.c;
    auto& routes = setup_start_diagnostics(t.s);
    const auto builder = setup_start::Index::find(0x103373a0);
    const auto handler = setup_start::Index::find(0x10337620);
    const auto primary = c.toc(-0x64c4), saved = c.u32(primary);
    const auto run = [&](bool original) {
        routes.entry_original[builder] = routes.entry_original[handler] = original;
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto screens = counts[builder], events = counts[handler];
        t.rebuild({800,600});
        const auto result = t.meanings();
        unsigned i = 0;
        while (i < t.controls() && c.u32(t.control(i) + 8) != 15) ++i;
        require(i < t.controls(), "Missing start season control");
        const auto expected = c.u32(t.control(i) + 0x48);
        c.put32(primary, 0);
        require(expected && t.invoke(0x10337620, {i}) == unsigned(-11) && c.u32(primary) == expected,
                "Season click lost the selected country");
        require(counts[builder] == screens + 1 && counts[handler] == events + 1, "Season routes");
        c.put32(primary, saved);
        return result;
    };
    const auto original = run(true);
    require(run(false) == original, "Season controls, text or styles changed");
}

// Exercise both a new staff record and a return to an existing one.
// Use the real edit controls and history, never the user's password or a save.
inline void compare_identity(const char* path, const std::filesystem::path& temp) {
    constexpr int nations[] = {-0x7a10, -0x7a20, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                               -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
    const auto run = [&](bool original, unsigned language, bool filled) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        constexpr unsigned entries[] = {0x10339920, 0x10339b80, 0x1033a2d0, 0x1033a6e0};
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        c.put8(c.r(2) - 0x35ac, language);
        if (!filled) c.put32(t.manager + 4, 0);
        t.invoke(entries[0], {});
        const auto staff = c.u32(t.manager + 4);
        if (filled) {
            require(staff == t.instance, "Replaced the existing manager");
        } else {
            const auto expected = c.u32(c.toc(-0x7b98)) + c.u32(c.toc(nations[language])) * 0x128;
            require(staff && c.u32(staff + 12) == expected && c.u16(staff + 0x5c) == 1966 &&
                    c.u8(staff + 0x6b) == 5, "Manager defaults");
            for (unsigned offset : {0x28, 0x2c, 0x30})
                require(!c.u8(c.u32(staff + offset)), "New manager name");
        }
        require(t.builder() == entries[1], "Identity history");
        const auto humans = c.u32(c.toc(-0x7a54));
        const auto password = t.invoke(0x10148eb0, {humans, 0});
        const auto confirmation = t.invoke(0x10149010, {humans, 0});
        c.put16(password, filled ? 0x4100 : 0);
        c.put16(confirmation, 0x4200);
        c.put16(c.u32(staff + 0x28), 0x4300);
        c.put16(c.u32(staff + 0x2c), 0x4400);
        t.rebuild({800, 600});
        const auto result = t.meanings();
        unsigned editors = 0;
        for (unsigned i = 0; i < t.controls(); ++i) {
            const auto at = t.control(i);
            if (!(c.u32(at + 12) & 8)) continue;
            require(c.u32(at + 0x40) == (editors < 2 ? 26u : 50u), "Identity field size");
            ++editors;
        }
        require(editors == (filled ? 4u : 3u), "Confirmation visibility");
        const auto edit = t.find(26), next = t.find(unsigned(-3));
        require(edit >= 0 && next >= 0, "Identity controls");
        require(t.invoke(entries[2], {unsigned(edit)}) == unsigned(-11) && !c.u8(confirmation) &&
                t.value(0) == (filled ? 3u : 0u), "Confirmation reset or focus");
        if (filled) c.put16(confirmation, 0x4100);
        require(t.invoke(entries[2], {unsigned(next)}) == unsigned(-4) && t.builder() == 0x1033a780,
                "Identity did not advance to nationality");
        for (unsigned i = 0; i < 4; ++i) {
            require(t.value(i) == unsigned(i == 2), "Nationality history");
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + (i == 2 ? 2 : 1), "Identity route");
        }
        return result;
    };
    for (unsigned language = 0; language < std::size(nations); ++language) {
        const auto reference = run(true, language, false);
        require(run(false, language, false) == reference, "Identity controls, text or styles changed");
    }
    const auto existing = run(true, 9, true);
    require(run(false, 9, true) == existing, "Existing manager controls changed");
    std::cout << "Identity to nationality passed for 11 languages and an existing manager\n";
}

// Navigate through the real filters and controls in independent temporary worlds.
// A nationality outside the major list must survive switching the filter back.
inline void compare_nationality(const char* path, const std::filesystem::path& temp) {
    const auto run = [&](bool original, unsigned language, unsigned incoming) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        constexpr unsigned entries[] = {0x1033a780, 0x1033b0a0, 0x1033b2e0};
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        constexpr auto compare = setup_start::Index::find(0x10355c90);
        routes.entry_original[compare] = original;
        c.put8(c.r(2) - 0x35ac, language);
        const auto primary = c.u32(c.toc(-0x7b98)) + c.u32(c.toc(-0x7a10)) * 0x128;
        c.put32(c.toc(-0x64c4), primary);
        c.put32(t.instance + 12, primary);
        t.invoke(0x1033a6e0, {});
        require(t.builder() == entries[0], "Missing nationality screen");
        std::vector<std::vector<std::uint8_t>> pages;
        const auto build = [&] {
            t.rebuild({800, 600});
            pages.push_back(t.meanings());
        };
        const auto click = [&](int i) {
            require(i >= 0, "Missing nationality control");
            return t.invoke(entries[1], {unsigned(i)});
        };
        build();
        std::vector<unsigned> major;
        for (unsigned i = 0; i < t.controls(); ++i)
            if (c.u32(t.control(i) + 8) == 30) major.push_back(c.u32(t.control(i) + 0x48));
        require(!major.empty() && major.size() <= 32 && t.find(unsigned(-2)) >= 0, "Major list or Back");
        require(click(t.find(28)) == unsigned(-11) && t.value(3) == 1, "Show all nationalities");
        t.set_value(0, 3);
        build();
        unsigned choice = 0, full = 0;
        for (unsigned i = 0; i < t.controls(); ++i) {
            const auto at = t.control(i);
            if (c.u32(at + 8) != 30) continue;
            ++full;
            const auto country = c.u32(at + 0x48);
            if (!choice && c.u32(at + 0x24) >= 3 && std::find(major.begin(), major.end(), country) == major.end())
                choice = i;
        }
        require(choice && full > major.size(), "No extra nationality");
        const auto chosen = c.u32(t.control(choice) + 0x48);
        require(click(choice) == unsigned(-11) && c.u32(t.instance + 12) == chosen && t.value(0) == 3,
                "Nationality selection or scroll");
        build();
        require(c.u32(t.control(choice) + 0x48) == chosen && (c.u32(t.control(choice) + 0x38) & 0x800),
                "Lost nationality highlight");
        require(click(t.find(29)) == unsigned(-11) && !t.value(3), "Show major nationalities");
        // Inject a fresh centring request with no matching row. A normal
        // filter change does not set it. Compare the request and the clamp.
        t.set_value(2, 1);
        c.set(14, incoming);
        build();
        const auto area = t.grid(t.value(1));
        const auto visible = c.u8(area + 0xbb1);
        const auto first = c.u32(area + 0x1fc);
        if (original)
            std::cout << "Nationality language " << language << " major " << major.size() << " all " << full
                      << " rows " << +visible << " requested " << int(t.value(0)) << " first " << first << '\n';
        require(t.value(0) == incoming - visible / 2 && !t.value(2) && c.u32(t.instance + 12) == chosen,
                "Missing selection centre or manager");
        require(click(t.find(unsigned(-2))) == unsigned(-2) && c.u32(t.instance + 12) == chosen,
                "Nationality Back command");
        require(click(t.find(unsigned(-3))) == unsigned(-4) && t.builder() == 0x1033b370 &&
                t.value(0) == primary && !t.value(1) && !t.value(2) && c.u32(t.instance + 12) == chosen,
                "Team screen confused the primary league with nationality");
        for (unsigned i = 0; i < 3; ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + std::array{4u, 5u, 1u}[i], "Nationality route");
        }
        const auto comparisons = counts[compare] - before[compare];
        require(comparisons > full, "Nationality list skipped the original name ordering callback");
        if (original) std::cout << "Nationality menu comparisons " << comparisons << '\n';
        return std::tuple{pages, first, comparisons};
    };
    for (unsigned language : {7u, 9u}) {
        for (unsigned incoming : {0u, 45u}) {
            const auto reference = run(true, language, incoming);
            require(run(false, language, incoming) == reference, "Nationality text, controls, styles or scrolling changed");
        }
    }
}

// Isolate the league command and the team screen on the same temporary
// world. Do not create a career or assume the intervening screens ran.
inline void compare_teams(const char* path, const std::filesystem::path& temp) {
    enum class Mode { missing, primary, multiple };
    const auto run = [&](bool original, Mode mode) {
        TransferScene t(path, temp);
        auto& c = t.c;
        // Seed screen history on the multi-country snapshot.
        t.invoke(0x1033a6e0, {});
        require(t.history() && t.display, "Missing screen manager tables");
        auto& routes = setup_start_diagnostics(t.s);
        constexpr unsigned entries[] = {0x103366f0, 0x1033b2e0, 0x1033b370, 0x1033bb70};
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        const auto table = c.toc(-0x7b44);
        for (unsigned i = 0; i < 34; ++i) {
            const auto nation = c.u32(table + i * 0x4c);
            if (nation) c.put8(nation + 0x120, 0);
        }
        const auto germany = c.u32(table + 17 * 0x4c), spain = c.u32(table + 29 * 0x4c);
        const auto primary = c.toc(-0x64c4), active = c.toc(-0x62b4);
        require(germany && spain, "Missing team selection countries");
        // Spain is playable with optional divisions. Move Germany to
        // background, then change only the primary pointer for the control.
        c.put8(germany + 0x120, 2);
        c.put8(spain + 0x120, 6);
        c.put32(primary, germany);
        c.put32(c.toc(-0x62b8), 2);
        c.put32(active, 2);
        if (mode != Mode::multiple) {
            c.put32(t.control(0) + 8, 14);
            c.put32(t.control(0) + 0x48, germany);
            require(t.invoke(entries[0], {0}) == unsigned(-11) && c.u32(active) == 1 && !c.u32(primary),
                    "Missing primary fixture");
            if (mode == Mode::primary) c.put32(primary, spain);
        }
        t.invoke(entries[1], {});
        require(t.builder() == entries[2] && t.value(0) == c.u32(primary), "Team opener country");
        std::vector<std::vector<std::uint8_t>> pages;
        const auto build = [&] {
            t.rebuild({800, 600});
            pages.push_back(t.meanings());
            unsigned clubs = 0, filters = 0, divisions = 0;
            for (unsigned i = 0; i < t.controls(); ++i) {
                const auto at = t.control(i);
                const auto action = c.u32(at + 8);
                if (action == 31) ++filters;
                if (c.i16(at + 0x72) != int(t.value(2))) continue;
                if (action == 2000) ++divisions;
                if (action != 2005 || c.u32(at + 0x20) % 3) continue;
                require(c.u32(c.u32(at + 0x48) + 0x2c) == t.value(0), "Club from another country");
                ++clubs;
            }
            require(t.controls() >= 2 && c.u32(t.control(t.controls() - 2) + 8) == unsigned(-2) &&
                    !c.u32(t.control(t.controls() - 1) + 8), "Team Back and inactive Next");
            require(clubs == divisions && filters == (mode == Mode::multiple ? 2u : 0u), "Team columns or filters");
            return clubs;
        };
        const bool multiple = mode == Mode::multiple;
        if (multiple) t.set_value(1, 1);
        const auto initial = build();
        require(initial == (multiple ? 36u : mode == Mode::primary ? 42u : 0u), "Initial team count");
        if (multiple) {
            const auto choose = [&](unsigned country) {
                unsigned i = 0;
                for (; i < t.controls(); ++i) {
                    const auto at = t.control(i);
                    if (c.u32(at + 8) == 31 && c.u32(at + 0x48) == country) break;
                }
                require(i < t.controls(), "Team country filter");
                return t.invoke(entries[3], {i});
            };
            require(!choose(germany) && t.value(1) == 1 && t.value(0) == germany, "Same country scroll");
            require(choose(spain) == unsigned(-11) && t.value(0) == spain && !t.value(1), "Country change");
            require(build() == 42, "Spain club count after switching countries");
        }
        // Inspect the command without dispatching the navigation it requests.
        require(t.invoke(entries[3], {unsigned(t.controls() - 2)}) == unsigned(-2), "Team Back command");
        if (mode == Mode::primary) {
            unsigned i = 0;
            for (; i < t.controls(); ++i) {
                const auto at = t.control(i);
                if (c.i16(at + 0x72) == int(t.value(2)) && c.u32(at + 8) == 2005 && !(c.u32(at + 0x20) % 3)) break;
            }
            require(i < t.controls() && t.invoke(entries[3], {i}) == unsigned(-4) && t.builder() == 0x1001e2b0,
                    "Club button destination");
        }
        const unsigned expected[] = {unsigned(!multiple), 1, multiple ? 2u : 1u,
                                     multiple ? 3u : mode == Mode::primary ? 2u : 1u};
        for (unsigned i = 0; i < 4; ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + expected[i], "Team route");
        }
        return pages;
    };
    for (auto mode : {Mode::missing, Mode::primary, Mode::multiple}) {
        const auto reference = run(true, mode);
        require(run(false, mode) == reference, "Team controls or text changed");
    }
    std::cout << "Team selection matched for missing primary (0), Spain (42) and Germany (36) to Spain (42)\n";
}

// Confirm the choice on separate copies of the reference week. The real
// dismissal, hire and knowledge-table routines run on both sides.
inline void compare_club_confirmation(const char* path, const std::filesystem::path& temp) {
    enum class Case { occupied, scheduled, accept, masked };
    const auto run = [&](bool original, Case test) {
        TransferScene t(path, temp);
        auto& c = t.c;
        unsigned club = test == Case::occupied ? t.managed : 0;
        const auto clubs = c.u32(c.toc(-0x7be8));
        for (unsigned i = 0; !club && i < c.u32(c.toc(-0x7b50)); ++i) {
            const auto at = clubs + i * 0x248;
            if (at != t.managed && c.u32(at + 0x30) == c.u32(t.managed + 0x30) && c.u32(at + 0x90)) club = at;
        }
        require(club && c.u32(club + 0x90), "Confirmation needs an incumbent");
        const auto incumbent = c.u32(club + 0x90);
        c.put32(t.manager + 4, 0);
        t.invoke(0x10339920, {});
        const auto staff = c.u32(t.manager + 4);
        require(staff && c.u32(staff + 0x1c) && !c.u32(staff + 0x24), "New manager record");
        c.put16(c.u32(staff + 0x28), 0x4300);
        c.put16(c.u32(staff + 0x2c), 0x4400);
        const auto job = c.u32(staff + 0x1c);
        const bool hire = test == Case::accept || test == Case::masked;
        const bool masked = test == Case::masked;
        if (test == Case::scheduled) {
            const auto queue = allocate(t.s, 0x40, true), match = allocate(t.s, 0x6c, true);
            c.put32(c.toc(-0x7420), queue);
            c.put32(queue + 0x1c, match);
            c.put32(queue + 0x24, 1);
            c.put32(match + 0x24, club);
        }
        c.put8(c.toc(-0x797c), masked);
        if (masked) {
            // The snapshot has neither host cursor handles for the progress
            // gauge nor an open history archive. Use the no-history sentinel.
            c.put8(c.toc(-0x5b14), 0);
            const auto stats = c.u32(c.toc(-0x7b3c));
            const auto players = c.u32(stats + 0x30), count = c.u32(stats + 0x34);
            require(players && count && count == c.u32(c.toc(-0x74d4)), "Player history table");
            for (unsigned i = 0; i < count; ++i) c.put32(players + i * 0x28 + 0x1c, unsigned(-1));
        }
        auto& routes = setup_start_diagnostics(t.s);
        constexpr unsigned entries[] = {0x1033bd50, 0x1033bdc0, 0x1033bfd0, 0x103414d0};
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        t.invoke(entries[0], {club});
        require(t.builder() == entries[1] && t.value(0) == club, "Club confirmation history");
        t.rebuild({800, 600});
        const auto controls = t.meanings();
        const auto no = t.find(32), yes = t.find(33);
        require(no >= 0 && yes >= 0, "Missing confirmation buttons");
        const auto records = [&] {
            return t.records({{club, 0x248}, {staff, 0x70}, {job, 0x3e}, {incumbent, 0x70},
                              {t.manager + 0x2581a0, 8}});
        };
        const auto initial = records();
        // Observe No without dispatching the return to the previous screen.
        require(t.invoke(entries[2], {unsigned(no)}) == unsigned(-2) && initial == records(), "No changed records");
        // Initialising knowledge visits every person and draws a progress gauge.
        t.s.budget = t.s.executed + (masked ? 2000000000u : 400000000u);
        c.set(3, yes);
        c.call(entries[2], return_sentinel);
        require(c.r(3) == (hire ? unsigned(-10) : unsigned(-4)), "Confirmation result");
        if (hire) {
            require(c.u32(club + 0x90) == staff && c.u32(staff + 0x24) == club && c.u8(staff + 0x6b) == 1 &&
                    c.u32(incumbent + 0x24) != club && !c.u32(t.manager + 0x2581a4), "Appointment links");
        } else {
            require(c.u32(club + 0x90) == incumbent && !c.u32(staff + 0x24) && c.u8(staff + 0x6b) == 5,
                    "Refused appointment changed manager");
        }
        auto result = records();
        if (masked) {
            const auto count = c.u32(c.toc(-0x7be4));
            const auto table = c.u32(c.toc(-0x7978));
            const auto knowledge = c.u32(table + (count - 1 - c.u32(staff)) * 4);
            require(knowledge && c.u32(knowledge + 4) == staff && c.u32(knowledge), "New manager knowledge");
            const auto levels = t.s.memory.copy_out(c.u32(knowledge), count * 12);
            result.insert(result.end(), levels.begin(), levels.end());
        }
        const unsigned expected[] = {1, 1, 2, unsigned(hire)};
        for (unsigned i = 0; i < 4; ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + expected[i], "Club confirmation route");
        }
        return std::pair{controls, result};
    };
    for (auto test : {Case::occupied, Case::scheduled, Case::accept, Case::masked}) {
        const auto reference = run(true, test);
        require(run(false, test) == reference, "Club confirmation controls, records, knowledge or RNG changed");
    }
    std::cout << "Club confirmation matched for No, occupied, scheduled and hiring with masking off and on\n";
}

#include "adaptive_network_setup_checks.hpp"
#include "adaptive_setup_archive_checks.hpp"
#include "adaptive_setup_regions_checks.hpp"
#include "adaptive_setup_auto_checks.hpp"
#include "adaptive_setup_release_checks.hpp"

inline void setup_screens(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    compare_network_setup(path, temp.path);
    compare_setup_archive(path);
    compare_regions(path, temp.path);
    compare_automatic(path);
    compare_world_release(path);
    compare_identity(path, temp.path);
    compare_nationality(path, temp.path);
    const auto nation_of_club = [](unsigned club) {
        return [club](TransferScene& t) {
            const auto base = t.c.u32(t.c.toc(-0x7be8));
            t.set_value(0, t.c.u32(base + club * 0x248 + 0x2c));
        };
    };
    const std::vector<SetupCase> cases{
        {"start season: one", 0x103373a0, SetupKind::choices, {}, nullptr},
        {"start season: one fabricated", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 1); }},
        {"start season: two", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 2); }},
        {"start season: five", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 5); }},
        {"start season: twelve", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 12); }},
        {"start season: twenty", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 20); }},
        {"start season: scrolling", 0x103373a0, SetupKind::choices, {}, [](TransferScene& t) { setup_seasons(t, 22); }, 0, true},
        {"network play", 0x10337890, SetupKind::choices, {}, nullptr},
        {"enter name", 0x10339b80, SetupKind::name_entry, {}, nullptr},
        {"nationality: major", 0x1033a780, SetupKind::list, {0, 0, 0, 0}, nullptr, 4},
        {"nationality: all", 0x1033a780, SetupKind::list, {0, 0, 0, 1}, nullptr, 4},
        {"team", 0x1033b370, SetupKind::list, {0, 0, 0, 0}, nation_of_club(600), 6},
    };
    for (const auto& scenario : cases) {
        for (bool adaptive : {false, true}) {
            try {
                select_new_screens(adaptive);
                TransferScene t(path, temp.path);
                auto& c = t.c;
                c.put32(c.u32(t.history()), scenario.builder);
                for (unsigned i = 0; i < scenario.values.size(); ++i) t.set_value(i, scenario.values[i]);
                if (scenario.prepare) scenario.prepare(t);
                if (scenario.builder == 0x103373a0) compare_start_seasons(t);
                const auto initial = [&] { std::vector<unsigned> v; for (unsigned i = 0; i < 4; ++i) v.push_back(t.value(i)); return v; }();
                bool on = adaptive;
                SetupShape shape;
                unsigned original_rows = 0;
                std::vector<std::uint8_t> old;
                const std::string name = std::string("Setup ") + scenario.name + (adaptive ? " adaptive" : " original");
                const auto records = [&] { return t.records(); };
                const auto pick = [&] {
                    for (unsigned i = 0; i < t.controls(); ++i) {
                        const int owner = c.i16(t.control(i) + 0x72);
                        const bool ours = owner >= 0 && (owner == shape.body || owner == shape.footer);  // typing reaches an edit field by focus, not by the picker
                        if (!ours || !c.u32(t.control(i) + 8) || !t.enabled(i)) continue;
                        const auto box = t.rect(t.control(i) + 0x10);
                        if (box.width() <= 0 || box.height() <= 0 || box.top < 145 || box.bottom > gui_canvas(t.s).height) continue;
                        // A row scrolled out of a list has no place to click.
                        if (owner == shape.body && owner >= 0) {
                            const auto table = t.rect(t.grid(unsigned(shape.body)));
                            if (box.left < table.left || box.right > table.right || box.top < table.top || box.bottom > table.bottom) continue;
                        }
                        const int got = t.hit(i);
                        require(got == int(i), (name + ": the original picker missed control " + std::to_string(i) + " action " +
                                                std::to_string(c.u32(t.control(i) + 8)) + " got " + std::to_string(got) + " owner " + std::to_string(owner) + " rect " + std::to_string(box.left) + "," + std::to_string(box.top) + "," + std::to_string(box.right) + "," + std::to_string(box.bottom) + " body " + std::to_string(shape.body) + " cell " + std::to_string(c.u32(t.control(i) + 0x20)) + "," + std::to_string(c.u32(t.control(i) + 0x24))).c_str());
                    }
                };
                const auto build = [&](GuiCanvas size) {
                    for (unsigned i = 0; i < initial.size(); ++i) t.set_value(i, initial[i]);
                    t.check_gate(on, (name + ": gate disagrees with the preference").c_str());
                    try { t.rebuild(size); } catch (const std::exception& e) { throw std::runtime_error(std::string(e.what()) + " at pc " + hex_address(t.s.pc) + " lr " + hex_address(t.c.lr())); }
                    shape = setup_shape(t, scenario, size);
                    switch (scenario.kind) {
                    case SetupKind::choices: require(shape.body >= 0 && shape.footer >= 0 && !shape.cells.empty(), (name + ": original panels absent").c_str()); break;
                    case SetupKind::name_entry:
                        require(shape.footer >= 0 && shape.fields[0] >= 0 && shape.fields[1] >= 0 && shape.fields[2] >= 0 && shape.fields[3] >= 0, (name + ": original fields absent").c_str()); break;
                    case SetupKind::list: require(shape.body >= 0 && shape.footer >= 0 && !shape.cells.empty(), (name + ": original table absent").c_str());
                        original_rows = c.u8(t.grid(unsigned(shape.body)) + 0xbb1); break;
                    }
                    old = t.layout(records, name.c_str());
                    if (!on || size.original() || scenario.declines) {
                        require(t.s.memory.copy_out(t.display, 0x129da8) == old, (name + ": a classic layout changed").c_str());
                        pick(); return;
                    }
                    switch (scenario.kind) {
                    case SetupKind::choices: verify_setup_choices(t, size, shape, name); break;
                    case SetupKind::name_entry: verify_setup_name(t, size, shape, name); break;
                    case SetupKind::list: verify_setup_list(t, size, shape, scenario, original_rows, name); break;
                    }
                    pick();
                };
                const GuiCanvas canvas = adaptive ? GuiCanvas{1280, 900} : GuiCanvas{800, 600};
                build(canvas);
                if (adaptive) {
                    for (const auto size : transfer_canvases()) build(size);
                    build(canvas);
                    const auto verify = [&] {
                        switch (scenario.kind) {
                        case SetupKind::choices: verify_setup_choices(t, canvas, shape, name); break;
                        case SetupKind::name_entry: verify_setup_name(t, canvas, shape, name); break;
                        case SetupKind::list: verify_setup_list(t, canvas, shape, scenario, original_rows, name); break;
                        }
                    };
                    if (!scenario.declines) {
                        const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                        const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
                        const auto set_rect = [&](unsigned at, ScreenRect b) { c.put32(at, b.left); c.put32(at + 4, b.top); c.put32(at + 8, b.right); c.put32(at + 12, b.bottom); };
                        verify();
                        // Mutants: each geometric promise, broken in the guest, must be refused by the checker.
                        const auto mutant = [&](const char* label, const std::function<void()>& mutate) {
                            mutate(); require_rejected(verify, label); restore();
                        };
                        const auto footer_grid = t.grid(unsigned(shape.footer));
                        mutant("footer left at the classic strip", [&] { set_rect(footer_grid, {100, 555, 790, 590}); });
                        mutant("last footer button drifted", [&] {
                            const auto at = t.control(shape.footer_buttons.back());
                            c.put32(at + 0x10, c.i32(at + 0x10) + 5); c.put32(at + 0x18, c.i32(at + 0x18) + 5);
                        });
                        if (scenario.kind == SetupKind::name_entry) {
                            mutant("second field at its classic place", [&] { set_rect(t.grid(unsigned(shape.fields[1])), {150, 279, 740, 339}); });
                            mutant("third field climbs onto the second", [&] {
                                auto b = t.rect(t.grid(unsigned(shape.fields[2]))); b.top -= 6; b.bottom -= 6; set_rect(t.grid(unsigned(shape.fields[2])), b);
                            });
                        } else {
                            mutant("panel left at the classic rectangle", [&] { set_rect(t.grid(unsigned(shape.body)), shape.classic_body); });
                            mutant("panel off center", [&] {
                                auto b = t.rect(t.grid(unsigned(shape.body))); b.left += 7; b.right += 7; set_rect(t.grid(unsigned(shape.body)), b);
                            });
                        }
                        if (scenario.kind == SetupKind::choices) {
                            mutant("a choice shifted off its column", [&] {
                                const auto at = t.control(shape.cells.front());
                                c.put32(at + 0x10, c.i32(at + 0x10) + 5); c.put32(at + 0x18, c.i32(at + 0x18) + 5);
                            });
                            mutant("a choice taller than its row", [&] {
                                const auto at = t.control(shape.cells.back()); c.put32(at + 0x1c, c.i32(at + 0x1c) + 12);
                            });
                        }
                        if (scenario.kind == SetupKind::list) {
                            mutant("one visible row fewer", [&] {
                                const auto at = t.grid(unsigned(shape.body)) + 0xbb1; c.put8(at, c.u8(at) - 1);
                            });
                            for (unsigned i = 0; i < t.controls(); ++i) {
                                if (c.i16(t.control(i) + 0x72) >= 0) continue;
                                const auto b = t.rect(t.control(i) + 0x10);
                                if (b.top != 145 || b.bottom != 165) continue;
                                mutant("the menu above the table left at its classic place", [&] {
                                    const auto at = t.control(i);
                                    if (b.left < 400) { c.put32(at + 0x10, 110); c.put32(at + 0x18, 235); }
                                    else { c.put32(at + 0x10, 655); c.put32(at + 0x18, 780); }
                                });
                                break;
                            }
                        }
                        verify();
                    }
                }
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string(scenario.name) + (adaptive ? " adaptive: " : " original: ") + e.what());
            }
        }
        std::cout << "setup " << scenario.name << ": geometry, original picker, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

// Game Settings: opened through its original opener (0x1033ce70, mode 1) and built as the screen manager builds a page (clear, builder,
// refresh of every grid), at six canvases, with the host rows (Debugging, New Screens, Parallel Matches) present. On the classic
// canvas the screen must be bit-for-bit what New Screens off builds; on a larger one it must keep every control, text, style and
// command and only move them: the dimming grid over the canvas, a panel centered in the area right of the career menu and at most
// 760 wide, the title, the version and Defaults row, the options and the pitch stripes behind them in the body, rows of at most
// 28px, and a compact Cancel/OK footer at the panel's right edge. The original handler answers Cancel and OK as before.
struct SettingsShape { int panel = -1, footer = -1; std::vector<unsigned> options; unsigned rows = 0; };

inline SettingsShape settings_shape(TransferScene& t) {
    SettingsShape r;
    const auto cover = t.rect(t.grid(0));
    const bool dimmed = cover.left == 0 && cover.top == 0 && cover.right >= 799 && cover.bottom >= 599;
    const unsigned first = dimmed ? 1 : 0;
    r.panel = int(first); r.footer = int(first + 1);
    for (unsigned i = first + 2; i < t.grids(); ++i)
        if (t.c.u8(t.grid(i) + 0xbb0) == 5) { r.options.push_back(i); r.rows = t.c.u8(t.grid(i) + 0xbb1); }
    return r;
}

inline void verify_settings(TransferScene& t, GuiCanvas size, const SettingsShape& shape, const std::string& name) {
    auto& c = t.c;
    const ScreenRect area{110, 30, size.width - 20, size.height - 30};
    require(t.rect(t.grid(0)) == ScreenRect{0, 0, size.width - 1, size.height - 1}, (name + ": the dimming grid does not cover the canvas").c_str());
    const auto panel = t.rect(t.grid(unsigned(shape.panel)));
    const int width = std::min(area.width(), 760), height = std::min(area.height(), int(shape.rows) * 28 + 165);
    require(panel.width() == width && panel.height() == height, (name + ": panel is not bounded (layout did not run?)").c_str());
    require(std::abs((panel.left - area.left) - (area.right - panel.right)) <= 1 && std::abs((panel.top - area.top) - (area.bottom - panel.bottom)) <= 1,
            (name + ": panel is not centered in the area right of the menu").c_str());
    // The kit's form: title 45, the version/Defaults toolbar, the body, then the 35-high buttons 10 above the panel's bottom.
    const ScreenRect fields{panel.left + 25, panel.top + 100, panel.right - 25, panel.bottom - 60};
    const ScreenRect body{panel.left + 20, panel.top + 95, panel.right - 20, panel.bottom - 55};
    require(shape.options.size() >= 3, (name + ": the option grids are missing").c_str());
    for (const auto i : shape.options)
        require(t.rect(t.grid(i)) == fields, (name + ": an options grid is not the body of the panel").c_str());
    const auto footer = t.rect(t.grid(unsigned(shape.footer)));
    require(footer == ScreenRect{panel.right - 310, panel.bottom - 45, panel.right - 10, panel.bottom - 10}, (name + ": footer is not compact at the panel's right edge").c_str());
    // Standalone controls: the title, the version and Defaults.
    bool title = false, version = false, defaults = false;
    std::vector<ScreenRect> buttons;
    unsigned stripes = 0;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i); const int owner = c.i16(at + 0x72);
        const auto box = t.rect(at + 0x10);
        if (owner < 0) {
            title |= box == ScreenRect{panel.left + 10, panel.top + 10, panel.right - 10, panel.top + 55};
            version |= box == ScreenRect{panel.left + 20, panel.top + 65, panel.left + 410, panel.top + 85};
            defaults |= box == ScreenRect{panel.right - 135, panel.top + 65, panel.right - 10, panel.top + 85} && c.u32(at + 8) == 39;
        } else if (owner == shape.footer) {
            if (c.u32(at + 8) == 40 || c.u32(at + 8) == 41) buttons.push_back(box);
            else if (!c.u8(at + 0x78)) {
                ++stripes;
                require(box.left >= body.left && box.right <= body.right && box.top >= body.top && box.bottom <= body.bottom,
                        (name + ": a pitch stripe escaped the body").c_str());
            }
        }
    }
    require(title && version && defaults, (name + ": the title, version or Defaults button is not in its row").c_str());
    require(stripes >= 10, (name + ": the pitch behind the options is missing").c_str());
    require(buttons.size() == 2 && buttons[0].left == footer.left && buttons[1].right == footer.right && std::abs(buttons[0].width() - buttons[1].width()) <= 1 &&
            buttons[0].right <= buttons[1].left && buttons[0].top == footer.top && buttons[0].bottom == footer.bottom,
            (name + ": Cancel and OK are not two equal flush buttons").c_str());
}

void game_settings_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    initialize_native_debugging(false);
    initialize_parallel_matches(temp.path / "Parallel.txt");
    for (unsigned language : {0u, 9u}) {
        std::vector<ScreenRect> baseline_boxes;
        std::int32_t baseline_cancel = 0, baseline_ok = 0;
        for (bool adaptive : {false, true}) {
            const std::string name = std::string("Game Settings (language ") + std::to_string(language) + (adaptive ? ") adaptive" : ") original");
            try {
                select_new_screens(adaptive);
                TransferScene t(path, temp.path);
                auto& c = t.c;
                c.put8(c.r(2) - 0x35ac, language);
                struct Services final : SemanticDependencyDispatch {
                    unsigned applied = 0;
                    void call(State& state, std::uint32_t entry, std::uint32_t continuation) override {
                        // The disk/video apply and the hardware defaults are other components.
                        if (entry == 0x1013feb0) { applied = state.r<4>(12); state.pc = continuation; }
                        else if (entry == 0x1013f570) state.pc = continuation;
                        else run_until(state, continuation);
                    }
                } services;
                const auto root = t.manager;
                const auto open = [&] { t.invoke(0x1033ce70, {1}); require(t.builder() == 0x1033d030, "Game Settings did not open as a modal frame"); };
                const auto close = [&] {
                    const auto node = c.u32(root + 0x10), previous = c.u32(node + 0x1f4);
                    require(previous && c.u8(node + 0x10), "Settings did not create a modal frame");
                    c.put32(root + 0x10, previous); c.put32(root + 0xc, previous); c.put32(previous + 0x1f8, 0);
                    c.put16(root + 0x14, c.i16(root + 0x14) - 1); c.put16(root + 0x16, c.i16(root + 0x16) - 1);
                    t.invoke(0x107735a0, {node});
                };
                const auto dispatch = [&](unsigned control) {
                    t.s.budget = t.s.executed + 400000000;
                    c.set(3, control); c.link(return_sentinel);
                    preferences_actions::dispatch_action(t.s, &services);
                    return std::int32_t(c.r(3));
                };
                bool on = adaptive;
                const auto build = [&](GuiCanvas size) {
                    t.rebuild(size);
                    const auto shape = settings_shape(t);
                    if (!on || size.original()) return shape;
                    verify_settings(t, size, shape, name);
                    // Every clickable option is where the original picker finds it.
                    unsigned clicked = 0;
                    for (unsigned i = 0; i < t.controls(); ++i) {
                        const auto at = t.control(i); const int owner = c.i16(at + 0x72);
                        const bool option = std::find(shape.options.begin(), shape.options.end(), unsigned(owner)) != shape.options.end();
                        if (!option || !c.u32(at + 8) || !t.enabled(i)) continue;
                        require(t.hit(i) == int(i), (name + ": the original picker missed option control " + std::to_string(i)).c_str());
                        ++clicked;
                    }
                    require(clicked >= 12, (name + ": too few options to click: " + std::to_string(clicked)).c_str());
                    return shape;
                };
                open();
                const auto classic = [&] {
                    t.rebuild({800, 600});
                    std::vector<ScreenRect> boxes;
                    for (unsigned i = 0; i < t.grids(); ++i) boxes.push_back(t.rect(t.grid(i)));
                    for (unsigned i = 0; i < t.controls(); ++i) boxes.push_back(t.rect(t.control(i) + 0x10));
                    return boxes;
                };
                const auto boxes = classic();
                const auto meanings = t.meanings();
                // The New Screens row shows the preference, so the texts and styles are compared within one run.
                if (!adaptive) baseline_boxes = boxes;
                else require(boxes == baseline_boxes, (name + ": the classic canvas differs from New Screens off").c_str());
                const GuiCanvas canvas = adaptive ? GuiCanvas{1280, 900} : GuiCanvas{800, 600};
                auto shape = build(canvas);
                if (adaptive) {
                    for (const auto size : transfer_canvases()) {
                        shape = build(size);
                        {
                            // The last bytes of a control are the picker's hover state, which hit() sets.
                            const auto stable = [](std::vector<std::uint8_t> bytes) {
                                const std::size_t per = 8 + 8 + 20 + 0x114;
                                for (std::size_t k = per - 4; k < bytes.size(); k += per) for (unsigned j = 0; j < 4; ++j) bytes[k + j] = 0;
                                return bytes;
                            };
                            const auto now = stable(t.meanings());
                            std::string where;
                            if (now != stable(meanings)) {
                                const std::size_t per = 8 + 8 + 20 + 0x114;
                                for (std::size_t k = 0; k < std::min(now.size(), meanings.size()); ++k)
                                    if (now[k] != stable(meanings)[k]) { where = " control " + std::to_string(k / per) + " byte " + std::to_string(k % per) + " size " + std::to_string(now.size()) + "/" + std::to_string(meanings.size()); break; }
                                if (where.empty()) where = " size";
                            }
                            require(now == stable(meanings), (name + ": a control, text, style or command changed" + where + " canvas " + std::to_string(size.width) + "x" + std::to_string(size.height)).c_str());
                        }
                    }
                    shape = build(canvas);
                    const auto verify = [&] { verify_settings(t, canvas, shape, name); };
                    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
                    const auto set_rect = [&](unsigned at, ScreenRect b) { c.put32(at, b.left); c.put32(at + 4, b.top); c.put32(at + 8, b.right); c.put32(at + 12, b.bottom); };
                    const auto mutant = [&](const char* label, const std::function<void()>& mutate) { mutate(); require_rejected(verify, label); restore(); };
                    verify();
                    mutant("panel left at the classic rectangle", [&] { set_rect(t.grid(unsigned(shape.panel)), {145, 50, 744, 549}); });
                    mutant("dimming grid left at the classic canvas", [&] { set_rect(t.grid(0), {0, 0, 799, 599}); });
                    mutant("footer left at the classic strip", [&] { set_rect(t.grid(unsigned(shape.footer)), {155, 509, 734, 539}); });
                    mutant("an options grid left at the classic body", [&] { set_rect(t.grid(shape.options.back()), {170, 150, 719, 484}); });
                    mutant("Defaults button left at its classic place", [&] {
                        for (unsigned i = 0; i < t.controls(); ++i) if (c.u32(t.control(i) + 8) == 39) set_rect(t.control(i) + 0x10, {609, 115, 734, 135});
                    });
                    mutant("a pitch stripe left at the classic body", [&] {
                        for (unsigned i = 0; i < t.controls(); ++i)
                            if (c.i16(t.control(i) + 0x72) == shape.footer && !c.u32(t.control(i) + 8) && !c.u8(t.control(i) + 0x78)) { set_rect(t.control(i) + 0x10, {165, 145, 724, 489}); break; }
                    });
                    verify();
                    // Back at the classic canvas, the original handler answers Cancel and OK as without New Screens.
                }
                // Cancel and OK through the original dispatcher, at the canvas the run has.
                const auto cancel_at = [&](unsigned action) {
                    for (unsigned i = 0; i < t.controls(); ++i) if ((c.u32(t.control(i) + 8) & 0xffff) == action) return int(i);
                    return -1;
                };
                const auto records = t.records();
                const auto random = random_state(t.s);
                const int cancel = cancel_at(40), ok = cancel_at(41);
                require(cancel >= 0 && ok >= 0 && t.hit(unsigned(cancel)) == cancel && t.hit(unsigned(ok)) == ok, (name + ": Cancel or OK is missing or not clickable").c_str());
                const auto result_cancel = dispatch(unsigned(cancel));
                require(t.records() == records && random_state(t.s) == random, (name + ": Cancel changed records or RNG").c_str());
                close(); open(); t.rebuild(canvas);
                const auto result_ok = dispatch(unsigned(ok));
                if (!adaptive) { baseline_cancel = result_cancel; baseline_ok = result_ok; }
                else require(result_cancel == baseline_cancel && result_ok == baseline_ok, (name + ": Cancel/OK answered differently").c_str());
            } catch (const std::exception& e) { throw std::runtime_error(name + ": " + e.what()); }
        }
        std::cout << "game settings (language " << language << "): classic equal to Off, adaptive geometry, picker, Cancel/OK, records/RNG preserved" << std::endl;
    }
    initialize_new_screens();
}

// Exercise only synthetic input in temporary copies. Keep both the holiday
// counters and the manager's individual flags visible across the commands.
inline void compare_manager_control(const char* path, const std::filesystem::path& temp) {
    enum class Case { cancel, active, retry, accept, switchGroup };
    const auto run = [&](bool original, bool entry, Case test) {
        TransferScene t(path, temp);
        auto& c = t.c;
        auto& routes = setup_start_diagnostics(t.s);
        const unsigned entries[] = {entry ? 0x1033c2a0u : 0x1033c900u, entry ? 0x1033c330u : 0x1033c970u,
                                    entry ? 0x1033c5b0u : 0x1033cc20u};
        const auto& counts = original ? routes.original_calls : routes.returns;
        const auto before = counts;
        for (auto pc : entries) routes.entry_original[setup_start::Index::find(pc)] = original;
        if (test != Case::active) c.put32(t.manager + 4, 0);
        if (test == Case::switchGroup) {
            t.invoke(0x10339920, {});
            require(c.u32(t.manager + 4) && c.u32(t.manager + 4) != t.instance, "Second human manager");
        }
        const auto humans = c.u32(c.toc(-0x7a54));
        const auto stored = t.invoke(0x10148eb0, {humans, t.instance});
        const auto input = t.invoke(0x10149010, {humans, t.instance});
        require(stored && input == stored + 50, "Manager record buffers");
        const auto record = stored - 0x9a01;
        for (unsigned i = 0; i < 100; ++i) c.put8(stored + i, 0);
        if (entry) c.put16(stored, 0x4100);
        c.put16(input, 0x4200);
        c.put8(record + 0x9984, 1);
        c.put8(record + 0x9a65, 1);
        c.put32(humans + 8, 1);
        c.put32(humans + 12, 1);
        t.invoke(entries[0], {t.instance});
        require(t.builder() == entries[1] && t.value(0) == t.instance && c.u8(input) == (entry ? 0 : 0x42),
                "Manager control opener");
        std::vector<std::vector<std::uint8_t>> pages;
        const auto build = [&] {
            t.rebuild({800, 600});
            pages.push_back(t.meanings());
        };
        build();
        if (entry) {
            const auto edit = t.find(34);
            require(edit >= 0 && c.u32(t.control(edit) + 0x40) == 50 && t.find(36) < 0, "Empty password editor");
            c.put16(input, test == Case::retry ? 0x4200 : 0x4100);
            require(t.invoke(entries[2], {unsigned(edit)}) == unsigned(-11), "Password edit command");
            build();
        }
        const auto cancel = t.find(entry ? 35 : 37), accept = t.find(entry ? 36 : 38);
        require(cancel >= 0 && accept >= 0, "Manager control actions");
        const auto result = t.invoke(entries[2], {unsigned(test == Case::cancel ? cancel : accept)});
        const bool warning = test == Case::active || test == Case::retry;
        const bool resumed = test == Case::accept || test == Case::switchGroup;
        require(result == (warning ? unsigned(-4) : unsigned(-9)), "Manager control result");
        require(c.u8(record + 0x9984) == !resumed && c.u8(record + 0x9a65) == !resumed &&
                c.u32(humans + 8) == !resumed && c.u32(humans + 12) == !resumed, "Manager availability");
        if (test == Case::retry) require(!c.u8(input) && c.u8(stored) == 0x41, "Retry cleared the wrong buffer");
        if (test == Case::accept) require(c.u32(t.manager + 4) == t.instance, "Missing manager key");
        if (test == Case::switchGroup) require(c.u32(t.manager + 0x30) == t.instance, "Missing queued manager");
        if (resumed) require(c.u32(t.manager + 0x2581b0) == c.toc(-0x63d4) &&
                             c.u32(t.manager + 0x2581b4) == c.toc(-0x63d8), "Manager callbacks");
        for (unsigned i = 0; i < 3; ++i) {
            const auto index = setup_start::Index::find(entries[i]);
            require(counts[index] == before[index] + (entry && i ? 2u : 1u), "Manager control route");
        }
        pages.push_back(t.records({{t.instance, 0x70}, {record + 0x9984, 0xe2}, {humans, 16},
                                  {t.manager, 0x58}, {t.manager + 0x2581a0, 24}}));
        return pages;
    };
    for (bool entry : {false, true}) {
        for (auto test : {Case::cancel, Case::active, Case::retry, Case::accept, Case::switchGroup}) {
            if (!entry && test == Case::retry) continue;
            const auto reference = run(true, entry, test);
            require(run(false, entry, test) == reference, "Manager control records, commands or text changed");
        }
    }
    std::cout << "Manager control matched for cancellation, active group, retry and both resume paths\n";
}

// The password form also uses the text-entry layout before any career
// exists. Check that preference separately from the two live dialog paths.
void setup_password_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    compare_manager_control(path, temp.path);
    require(screen_template(0x1033c330) == ScreenTemplate::text_entry, "Enter Password is not mapped to the text entry layout");
    for (bool adaptive : {false, true}) {
        select_new_screens(adaptive);
        TransferScene t(path, temp.path);
        auto& c = t.c;
        c.put32(c.u32(t.history()), 0x1033c330);
        const auto instance = c.u32(t.manager + 4);
        c.put32(t.manager + 4, 0);
        require(adaptive_screen_available(t.s, 0x1033c330) == adaptive, "Password gate disagrees with the preference without a career");
        c.put32(t.manager + 4, instance);
        require(adaptive_screen_available(t.s, 0x1033c330) == adaptive, "Password gate disagrees with the preference");
        if (adaptive) {
            c.put16(t.manager + 0x2c58, 1); require(!adaptive_screen_available(t.s, 0x1033c330), "Password gate accepted a modal group"); c.put16(t.manager + 0x2c58, 0);
            c.put32(t.manager + 0x2c64, 1); require(!adaptive_screen_available(t.s, 0x1033c330), "Password gate accepted a network session"); c.put32(t.manager + 0x2c64, 0);
            // The two network-session screens stay classic: their builders open the session.
            for (const auto builder : {0x10337ca0u, 0x10338370u}) {
                c.put32(c.u32(t.history()), builder);
                require(!adaptive_screen_available(t.s, builder), "A network setup screen opted in");
            }
        }
    }
    std::cout << "setup password: mapped to the text entry layout, gate before a career, modal and network sessions refused" << std::endl;
    initialize_new_screens();
}

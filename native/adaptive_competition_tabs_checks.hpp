// The competition screen's other tabs (sections 5-10 of builder 0x10065340): the two team lists, the season
// statistics, the group table and the club ranking. The builder runs on the world snapshot for a league (tabs 7, 8, 10),
// a cup without entries (tab 5) and a cup with a qualified list (tab 6); the group table (tab 9) needs a record the
// snapshot has not produced yet, so the check supplies a private one with the layout the original reads. Everything is
// answered through the original builder and handler. Needs ref-week/initial.snapshot.
void competition_tabs_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(true);
    Clock clock; clock.idle_input = true;
    auto state = std::make_unique<State>(); auto& s = *state;
    load_match_snapshot(s, path); s.code_fragment_observer = &clock;
    guest::Cpu c(s); c.set(2, c.u32(c.sp() + 0x14));
    const auto manager = c.toc(-0x7bb0);
    c.put16(manager + 0x2c58, 0);
    std::filesystem::create_directories(temp.path / "user" / "Files");
    s.platform = std::make_shared<NativePlatform>(temp.path / "game", temp.path / "user", AudioMode::offline);
    const auto scratch = allocate(s, 32, true); world(s, scratch, scratch + 16);
    require(s.platform->resize_gui_canvas(s, {801,601}) && s.platform->resize_gui_canvas(s, {800,600}),
            "Competition tabs pixel initialization");
    unsigned active_section = 0;
    const auto invoke = [&](unsigned entry, std::initializer_list<unsigned> args) {
        unsigned reg = 3; for (auto arg : args) c.set(reg++, arg);
        s.budget = s.executed + 400000000;
        try { c.call(entry, return_sentinel); }
        catch (const std::exception& error) {
            throw std::runtime_error("Competition tab " + std::to_string(active_section) + " " + hex_address(entry) +
                                     " at " + hex_address(s.pc) + ": " + error.what());
        }
        return c.r(3);
    };
    constexpr unsigned builder = 0x10065340, handler = 0x1006d500;
    const auto display = c.u32(manager + 0x24);
    const GuestScreen screen{c, display};
    const auto grid = [&](unsigned i) { return screen.grid(i); };
    const auto control = [&](unsigned i) { return screen.control(i); };
    const auto rect = [&](unsigned at) { return screen.rect(at); };
    const auto open = [&](unsigned id) {
        invoke(0x100648e0, {c.u32(c.toc(-0x7bbc)) + id * 0x6c, 0xfffffffeu, 0xffffffffu, 0});
        require(c.u32(c.u32(c.u32(manager + 0x10))) == builder && c.u32(c.u32(manager + 0x10) + 0x14),
                "Competition screen did not open");
    };
    const auto history = [&] { return c.u32(manager + 0x10); };
    const auto setting = [&](unsigned slot) { return history() + 0x14 + slot * 8; };
    const auto find = [&](const auto& predicate) {
        for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i)
            if (predicate(control(i))) return i;
        throw std::runtime_error("Missing competition tab control");
    };
    const auto hit = [&](unsigned index) {
        const auto box = rect(control(index) + 0x10);
        c.put32(c.toc(-0x5c10), (box.left + box.right) / 2);
        c.put32(c.toc(-0x5c14), (box.top + box.bottom) / 2);
        c.put8(c.toc(-0x7bac), 1); c.put8(c.toc(-0x5c0c), 0);
        return std::int16_t(invoke(c.u8(display) == 1 ? 0x1071aa10 : 0x1071a280, {display}));
    };
    const auto meanings = [&] {
        std::vector<std::uint8_t> bytes;
        for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i)
            for (const auto [offset, size] : {std::pair{8u,8u}, {0x20u,8u}, {0x38u,20u}, {0x68u,0x114u}}) {
                const auto part = s.memory.copy_out(control(i) + offset, size);
                bytes.insert(bytes.end(), part.begin(), part.end());
            }
        return bytes;
    };
    // The original grid of each tab: its top row and column counts.
    const auto original_shape = [](unsigned section, unsigned columns, int top, unsigned type) {
        if (section <= 6) return top == 125 && columns == 4 && type == 0;
        if (section <= 8) return top == 190 && columns == 4 && type == 2;
        if (section == 9) return (top == 125 || top == 190) && (columns == 7 || columns == 8) && type == 2;
        return top == 165 && (columns == 7 || columns == 1) && type == 2;
    };
    unsigned body_index = 0;
    bool header = false;   // tab 9 draws its stage menu and heading only when the competition has stages
    const auto build = [&](unsigned section, GuiCanvas canvas, bool enabled) {
        active_section = section;
        select_new_screens(enabled);
        require(s.platform->resize_gui_canvas(s, canvas), "Competition tabs resize");
        c.put32(setting(1), section);
        require(adaptive_screen_available(s, builder) == enabled, "Wrong competition tabs gate");
        invoke(0x10719560, {display, 1, 0}); invoke(builder, {});
        require(c.u32(setting(1)) == section, "The competition does not offer this tab");
        const auto count = c.u16(display + 0x129da4);
        body_index = count;
        for (unsigned i = 0; i < count; ++i) {
            const auto box = rect(grid(i));
            if (box.left == 110 && box.right == 780 && box.bottom == 500 && original_shape(section, screen.columns(grid(i)), box.top, c.u32(grid(i)+0x18)))
                body_index = i;
        }
        require(body_index < count, "Original competition tab list missing");
        const auto body = grid(body_index);
        const auto old = rect(body);
        const bool message = screen.columns(body) == 1;
        const int old_rows = c.u8(body + 0xbb1), last = c.i32(body + 0x14), scroll = c.i32(body + 0x1fc);
        unsigned footers = 0;
        for (unsigned i = 0; i < count; ++i)
            if ((rect(grid(i)) == ScreenRect{100,555,790,590} || rect(grid(i)) == ScreenLayout{canvas}.footer()) && screen.columns(grid(i)) == 2 && screen.rows(grid(i)) == 1) ++footers;
        require(footers >= 1, "Competition tab footer missing");
        const auto original = s.memory.copy_out(display, 0x129da8), semantic = meanings();
        const auto saved_history = s.memory.copy_out(history(), 0x1f4), rng = random_state(s);
        const auto saved_comp = s.memory.copy_out(c.u32(setting(0)), 0xec);
        const auto registers = s.registers; const auto unique = s.unique; const auto pc = s.pc;
        const auto stack_base = c.sp() - 0x8000;
        const auto stack = s.memory.copy_out(stack_base, 0x8100);
        layout_built_screen(s, display, builder);
        require(meanings() == semantic, "Competition tab layout changed labels, styles, actions or payloads");
        require(s.memory.copy_out(history(), 0x1f4) == saved_history && s.memory.copy_out(c.u32(setting(0)), 0xec) == saved_comp &&
                random_state(s) == rng, "Competition tab layout changed game state");
        require(s.registers == registers && s.unique == unique && s.pc == pc &&
                s.memory.copy_out(stack_base, 0x8100) == stack, "Competition tab layout changed guest ABI");
        if (!enabled || canvas.original()) {
            require(s.memory.copy_out(display, 0x129da8) == original, "Classic competition tab display changed");
        } else {
            // The promises of the layout; each is also broken below and must be refused.
            const auto verify = [&] {
                const auto panel = rect(body);
                const int rows = c.u8(body + 0xbb1);
                require(panel.top == old.top && panel.width() == std::min(1600, canvas.width - 130) &&
                        panel.left == 110 + (canvas.width - 130 - panel.width()) / 2 && panel.bottom <= canvas.height - 100,
                        "Competition tab list exceeds its panel");
                if (message) require(rows == old_rows, "Competition tab message rows changed");
                else {
                    const bool teams = section == 5 || section == 6;
                    require(rows >= old_rows && rows <= 30 && (teams ? rows <= std::max(old_rows, last + 1) :
                            canvas.height < 900 || rows > old_rows), "Competition tab rows did not adapt");
                    require(c.i32(body + 0x1fc) == std::clamp(scroll, 0, std::max(0, last+1-rows)) &&
                            bool(c.u8(body + 0xbef)) == (last+1 > rows), "Competition tab scrollbar or scroll position");
                    for (int row = old_rows; row < rows; ++row)
                        require(c.u8(body + 0xbd0 + row) == 1, "New competition tab row lacks a weight");
                }
                unsigned strips = 0, footer = 0, left_menu = 0, right_menu = 0, band = 0;
                for (unsigned i = 0; i < count; ++i) {
                    const auto box = rect(grid(i));
                    if (box == ui::upper_tab_bar(ScreenLayout{canvas}.page(1600).left-10,ScreenLayout{canvas}.page(1600).right+10) ||
                        box == ui::lower_tab_bar(canvas,ScreenLayout{canvas}.page(1600).left-10,ScreenLayout{canvas}.page(1600).right+10)) ++strips;
                    if (box == ScreenRect{panel.right - 2 * ui::button_width(0),canvas.height-45,panel.right,canvas.height-10}) {
                        ++footer;
                        require(c.u8(grid(i)+0xbb2) == 1 && c.u8(grid(i)+0xbb3) == 1, "Competition tab footer widths");
                    }
                }
                for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i) {
                    const auto box = rect(control(i) + 0x10);
                    if (c.i16(control(i) + 0x72) >= 0) continue;
                    if (box == ScreenRect{panel.left,125,panel.left+125,145}) ++left_menu;
                    if (box == ScreenRect{panel.right-125,125,panel.right,145}) ++right_menu;
                    if (box == ScreenRect{panel.left,150,panel.right,185} || box == ScreenRect{panel.left,125,panel.right,160}) ++band;
                }
                const auto print = find([&](unsigned at) { return rect(at+0x10) == ScreenRect{canvas.width-90,15,canvas.width-15,35}; });
                require(c.i16(control(print)+0x72) < 0 && strips == 4 && footer == footers,
                        "Competition tab navigation geometry");
                require(left_menu == (section == 7 || section == 8 ? 1u : 0u) && (section == 8 || (section == 9 && header) ? right_menu >= 1 : right_menu == 0) &&
                        (section < 7 || band == (section == 9 && !header ? 0u : 1u)), "Competition tab menus or heading band did not follow the panel");
            };
            try { verify(); } catch (const std::exception& error) {
                throw std::runtime_error(std::string(error.what()) + " (tab " + std::to_string(section) + ", " +
                                         std::to_string(canvas.width) + "x" + std::to_string(canvas.height) + ")");
            }
            const auto body_box = rect(body);
            screen.write(body, {body_box.left + 1, body_box.top, body_box.right + 1, body_box.bottom});
            require_rejected(verify, "competition tab list shifted off its panel");
            screen.write(body, body_box);
            if (!message) {
                const auto rows = c.u8(body + 0xbb1);
                screen.set_rows(body, 31);
                require_rejected(verify, "competition tab list with more than 30 rows");
                screen.set_rows(body, rows);
            }
            verify();
        }
        for (unsigned i = 0; i < count; ++i) {
            invoke(0x10714630, {grid(i)}); invoke(0x10714110, {grid(i),0});
        }
        return body;
    };

    // A league (id 262): season statistics (7, 8) and the club ranking (10).
    open(262);
    for (const auto section : {7u, 8u, 10u}) {
        build(section, {800,600}, true);
        build(section, {1280,900}, false);
        build(section, {1280,900}, true);
        build(section, {801,601}, true);
        build(section, {3200,1800}, true);
    }
    // The tab strip answers the original handler: the next tab opens through it. (The season menus are plain
    // controls without an action of their own; verify() holds their rectangles.)
    build(7, {1280,900}, true);
    const auto next_tab = find([&](unsigned at) { return c.u32(at+8) == 2 && c.u32(at+0x48) == 8 && rect(at+0x10).top >= 80; });
    require(hit(next_tab) == int(next_tab) && std::int32_t(invoke(handler, {next_tab})) == -11 && c.u32(setting(1)) == 8,
            "Competition tab switch");
    build(8, {3200,1800}, true);
    // A cup with a qualified list (id 404, tab 6) and one without (id 406, tab 5).
    open(404);
    for (const auto size : {GuiCanvas{800,600}, {1280,900}, {3200,1800}}) build(6, size, true);
    build(6, {1280,900}, false);
    build(10, {3200,1800}, true);   // the ranking's message
    open(406);
    for (const auto size : {GuiCanvas{800,600}, {1280,900}, {3200,1800}}) build(5, size, true);
    build(5, {1280,900}, false);

    // The group table (tab 9): a private record of 40 clubs in the shape the original reads: 24-byte entries
    // (club, float, season, goals ...), with and without the extra third counter (the byte at +0x14).
    open(262);
    const auto competition = c.u32(setting(0));
    const auto table = allocate(s, 40 * 0x18, true);
    const auto stages = allocate(s, 4, true);
    const auto saved_stage_fields = s.memory.copy_out(competition + 0xc, 4), saved_last = s.memory.copy_out(competition + 0x30, 4);
    for (const int third : {1, -1}) {
        for (unsigned i = 0; i < 40; ++i) {
            const auto at = table + i * 0x18;
            c.put32(at, i); c.put32(at + 4, 0x3f800000); c.put16(at + 8, 2002);
            c.put16(at + 10, 5 + i); c.put8(at + 12, i % 7); c.put16(at + 14, 3); c.put8(at + 16, 2);
            c.put16(at + 18, 4); c.put8(at + 20, third == 1 ? 1 : 0xff);
        }
        c.put32(competition + 0x18, table); c.put16(competition + 0x34, 40);
        for (const bool with_stage : {false, true}) {
            // With one stage (the competition itself) the tab also draws its stage menu and heading.
            header = with_stage;
            if (with_stage) { c.put32(stages, competition); c.put32(competition + 0xc, stages); c.put32(competition + 0x30, 0); }
            for (const auto size : {GuiCanvas{800,600}, {1280,900}, {3200,1800}}) build(9, size, true);
            build(9, {1280,900}, false);
        }
        s.memory.copy_in(competition + 0xc, saved_stage_fields); s.memory.copy_in(competition + 0x30, saved_last);
        header = false;
        // The tab the original hides when there is no record: it falls back to the standings.
        c.put32(competition + 0x18, 0);
        select_new_screens(true);
        c.put32(setting(1), 9);
        invoke(0x10719560, {display, 1, 0}); invoke(builder, {});
        require(c.u32(setting(1)) == 1, "Group table offered without a record");
    }
    initialize_new_screens();
}

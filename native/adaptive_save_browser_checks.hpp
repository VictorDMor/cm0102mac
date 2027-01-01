// The saved-game browser (save_browser.cpp, New Screens on) over a career (ref-week): Load, Save and Delete with 0, 3,
// 12 and 40 saves (the catalogue stubbed by LoadBrowserFiles, adaptive_load_browser_checks.hpp; no save is opened) at six
// canvases. Checked: the plan's structure (one dialog at most 1400 wide and centred; Save's field with its label and
// input box; the status line; the header row over the list; list and details sharing their top and bottom on wide
// canvases, stacked on narrow ones; Cancel and the primary button as the kit's row right-aligned to the dialog in the
// footer band), the rows' pick action and the original Cancel/OK routing through the game's picker, the status line
// naming the save a picked name replaces or deletes, Save's proposed name (<club>-YYYYMMDD, from the human's club and
// the game date read independently through DATE.CPP's routines), and the original's preset name with New Screens Off.
// RNG and the human's records stay as they were.
inline std::string expected_save_name(guest::Cpu& c) {
    const auto ui = c.toc(-0x7bb0);
    const auto staff = c.u32(ui + 4);
    require(staff, "Save-browser fixture has no human manager");
    std::string club = "Desempregado";
    if (const auto record = c.u32(staff + 0x24)) {
        club.clear();
        for (unsigned i = 0; i < 0x1a && c.u8(record + 0x221 + i); ++i) club.push_back(char(c.u8(record + 0x221 + i)));
    }
    std::string clean;
    for (const char ch : club) if (ch != ':' && ch != '/' && ch != '.' && ch != '\\') clean.push_back(ch);
    const auto today = c.toc(-0x7b80);
    const auto registers = c.s.registers;
    const int day = cm::aot::date::day_of_month(c, today), month = cm::aot::date::month(c, today) + 1, year = c.u16(today + 2);
    c.s.registers = registers;
    char suffix[16];
    std::snprintf(suffix, sizeof suffix, "-%04d%02d%02d", year, month, day);
    if (clean.size() + std::strlen(suffix) > 30) clean.resize(30 - std::strlen(suffix));
    return clean + suffix;
}

// The RNG after the classic dialog's first build from the same state: the dialog's shared opening (its screen and
// title) draws from it, before the browser's branch.
struct ClassicDialog { std::vector<std::uint8_t> rng; std::string name; bool adaptive = false; };
inline ClassicDialog classic_dialog(const char* path, const std::filesystem::path& root, unsigned mode,
                                                    unsigned files_count, GuiCanvas canvas) {
    select_new_screens(false);
    Clock clock; clock.idle_input = true;
    auto state = std::make_unique<State>(); auto& s = *state;
    load_match_snapshot(s, path); s.code_fragment_observer = &clock;
    guest::Cpu c(s); c.set(2, c.u32(c.sp() + 0x14));
    const auto ui = c.toc(-0x7bb0); c.put16(ui + 0x2c58, 0);
    const auto display = c.u32(ui + 0x24);
    s.platform = std::make_shared<NativePlatform>(root / "game", root / "user", AudioMode::offline, EventMode::isolated);
    const auto scratch = allocate(s, 2048, true);
    world(s, scratch, scratch + 16);
    require(s.platform->resize_gui_canvas(s, {801,601}) && s.platform->resize_gui_canvas(s, canvas), "Classic dialog canvas");
    const auto text = [&](unsigned at, std::string_view value) {
        for (unsigned i = 0; i <= value.size(); ++i) c.put8(at + i, i < value.size() ? value[i] : 0);
        return at;
    };
    const auto invoke = [&](unsigned entry, std::initializer_list<unsigned> args) {
        unsigned reg = 3; for (auto arg : args) c.set(reg++, arg);
        s.budget = s.executed + 100000000; c.call(entry, return_sentinel);
    };
    LoadBrowserFiles files(files_count);
    files.native_callers = true;
    c.put32(c.sp() + 0x38, c.u16(c.toc(-0x7bc8))); c.put32(c.sp() + 0x3c, 5);
    for (unsigned offset : {0x40u, 0x44u, 0x48u, 0x4cu}) c.put32(c.sp() + offset, 0);
    invoke(0x100edf20, {text(scratch + 64, "Gravar Jogo"), text(scratch + 128, "Escolha Nome Ficheiro"), mode,
        text(scratch + 256, "fixture-saves"), text(scratch + 512, ".sav"), text(scratch + 768, "Jogador"), c.toc(-0x63c4),
        c.u16(c.toc(-0x7bc4))});
    ClassicDialog result;
    const auto name = c.u32(c.u32(ui + 0x10) + 0x14 + 7 * 8);
    for (unsigned i = 0; i < 31 && c.u8(name + i); ++i) result.name.push_back(char(c.u8(name + i)));
    result.adaptive = adaptive_screen_available(s, 0x100ee220);
    invoke(0x10719560, {display, 1, 0}); invoke(0x100ee220, {});
    select_new_screens(true);
    result.rng = random_state(s);
    return result;
}

void save_browser_builder(const char* path, bool start = false) {
    // The career's own save name, from the original path of its last load or save.
    using cm::aot::file_screens::career_file_name;
    require(career_file_name("Macintosh HD:Games:CM:Saves:Hartlepool-20080909.sav", ".sav") == "Hartlepool-20080909" &&
            career_file_name("Jogador.SAV", ".sav") == "Jogador" && career_file_name("/Users/x/Saves/Reading.sav", ".sav") == "Reading" && career_file_name("Disk:Folder:", ".sav").empty() &&
            career_file_name("Disk:.sav", ".sav") == ".sav" && career_file_name("Disk:Notes.txt", ".sav") == "Notes.txt" &&
            career_file_name("Disk:" + std::string(40, 'x') + ".sav", ".sav") == std::string(30, 'x'),
            "Save-browser: the career's save name is not its path's file name");
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    for (const unsigned mode : {1u, 0u, 2u})
    for (const unsigned files_count : {0u, 3u, 12u, 40u})
    for (const auto canvas : {GuiCanvas{800,600}, GuiCanvas{801,601}, GuiCanvas{800,900},
                              GuiCanvas{1440,600}, GuiCanvas{1280,900}, GuiCanvas{3200,1800}}) {
        if (start && mode == 1) continue; // No Save command before a career.
        select_new_screens(true);
        Clock clock; clock.idle_input = true;
        auto state = std::make_unique<State>(); auto& s = *state;
        load_match_snapshot(s, path); s.code_fragment_observer = &clock;
        guest::Cpu c(s); c.set(2, c.u32(c.sp() + 0x14));
        const auto ui = c.toc(-0x7bb0); c.put16(ui + 0x2c58, 0);
        const auto display = c.u32(ui + 0x24);
        s.platform = std::make_shared<NativePlatform>(temp.path / "game", temp.path / "user", AudioMode::offline, EventMode::isolated);
        const auto scratch = allocate(s, 2048, true);
        world(s, scratch, scratch + 16);
        require(s.platform->resize_gui_canvas(s, {801,601}) && s.platform->resize_gui_canvas(s, canvas), "Save-browser canvas");
        const auto where = std::string(" (mode ") + std::to_string(mode) + ", " + std::to_string(files_count) + " saves, " +
                           std::to_string(canvas.width) + "x" + std::to_string(canvas.height) + ")";
        const auto text = [&](unsigned at, std::string_view value) {
            for (unsigned i = 0; i <= value.size(); ++i) c.put8(at + i, i < value.size() ? value[i] : 0);
            return at;
        };
        const auto string_at = [&](unsigned at) {
            std::string value;
            for (unsigned i = 0; i < 256 && c.u8(at + i); ++i) value += char(c.u8(at + i));
            return value;
        };
        const auto invoke = [&](unsigned entry, std::initializer_list<unsigned> args) {
            unsigned reg = 3; for (auto arg : args) c.set(reg++, arg);
            s.budget = s.executed + 100000000;
            try { c.call(entry, return_sentinel); }
            catch (const std::exception& error) {
                throw std::runtime_error("Save browser " + hex_address(entry) + " at " + hex_address(s.pc) + where + ": " + error.what());
            }
            return c.r(3);
        };
        const auto check = [&](bool ok, const std::string& what) { if (!ok) throw std::runtime_error("Save browser: " + what + where); };
        // The classic dialog's reference, first: its catalogue stub cannot be installed while this case's is (the stub
        // chains to the previous one through a shared pointer).
        const bool reference = files_count == 3 || (mode == 1 && files_count == 0 && canvas == GuiCanvas{800,600});
        const auto classic = reference ? classic_dialog(path, temp.path, mode, files_count, canvas) : ClassicDialog{};
        select_new_screens(true);
        LoadBrowserFiles files(files_count);
        files.native_callers = true;
        const auto filter = c.toc(-0x63c4);
        const auto open = [&] {
            c.put32(c.sp() + 0x38, c.u16(c.toc(-0x7bc8))); c.put32(c.sp() + 0x3c, 5);
            for (unsigned offset : {0x40u, 0x44u, 0x48u, 0x4cu}) c.put32(c.sp() + offset, 0);
            invoke(0x100edf20, {text(scratch + 64, "Gravar Jogo"), text(scratch + 128, "Escolha Nome Ficheiro"), mode,
                text(scratch + 256, "fixture-saves"), text(scratch + 512, ".sav"), text(scratch + 768, "Jogador"), filter,
                c.u16(c.toc(-0x7bc4))});
        };
        const auto staff = c.u32(ui + 4);
        check(start == !staff, "unexpected manager in browser fixture");
        const auto staff_bytes = staff ? s.memory.copy_out(staff, 0x70) : std::vector<std::uint8_t>{};
        open();
        const auto history = c.u32(ui + 0x10);
        const auto setting = [history](unsigned index) { return history + 0x14 + index * 8; };
        check(c.u32(c.u32(history)) == 0x100ee220 && adaptive_screen_available(s, 0x100ee220), "the opener did not reach the browser");
        const auto name = c.u32(setting(7));
        if (mode == 1) check(string_at(name) == expected_save_name(c), "Save proposed '" + string_at(name) + "', not " + expected_save_name(c));
        else check(string_at(name).empty(), "Load or Delete started with a name");

        const auto grid = [display](unsigned i) { return display + 4 + i * 0xbf0; };
        const auto control = [display](unsigned i) { return display + 0xba864 + i * 0x17c; };
        const auto rect = [&](unsigned at) { return ScreenRect{c.i32(at), c.i32(at + 4), c.i32(at + 8), c.i32(at + 12)}; };
        const auto build = [&] {
            invoke(0x10719560, {display, 1, 0}); invoke(0x100ee220, {});
            for (unsigned i = 0; i < c.u16(display + 0x129da4); ++i) { invoke(0x10714630, {grid(i)}); invoke(0x10714110, {grid(i), 0}); }
        };
        build();
        const auto rng_built = random_state(s);
        const int line_height = c.i32(c.toc(-0x740c)) != -1 ? 21 : c.i32(c.toc(-0x3bdc) + 3 * 0x1404);
        const bool save = mode == 1, status_line = mode != 0;
        const auto g = cm::aot::file_screens::saved_game_geometry(canvas, std::max(line_height, 1), save, status_line);
        const ScreenLayout shell{canvas};
        const auto content = shell.content();
        // The plan's promises, independently of the geometry's own arithmetic.
        check(g.dialog.width() <= 1400 && g.dialog.left >= content.left && g.dialog.right <= content.right &&
              std::abs((g.dialog.left - content.left) - (content.right - g.dialog.right)) <= 1, "dialog not capped and centred");
        check(g.header.left == g.dialog.left && g.list.left == g.dialog.left && g.list.top == g.header.bottom &&
              g.list.bottom <= g.dialog.bottom && g.panel.bottom == g.dialog.bottom, "list and details do not fill the dialog");
        if (!g.compact)
            check(g.panel.top == g.header.top && g.panel.bottom == g.list.bottom && g.panel.left > g.list.right &&
                  g.panel.right == g.dialog.right, "details do not share the list's top and bottom beside it");
        else check(g.panel.top > g.list.bottom && g.panel.left == g.dialog.left && g.panel.right == g.dialog.right, "details not under the list");
        if (save) check(g.label.left == g.dialog.left && g.field.left > g.label.right && g.field.top == g.label.top &&
                        g.field.right == g.list.right && g.status.top >= g.field.bottom && g.header.top > g.status.bottom,
                        "field, status and list out of order");
        check(g.buttons.right == g.dialog.right && g.buttons.top == shell.footer().top && g.buttons.bottom <= canvas.height &&
              g.buttons.left > g.dialog.left, "buttons not the dialog's right-aligned footer row");
        // The guest's grids are the geometry's.
        const auto list = c.u32(setting(15));
        check(list < c.u16(display + 0x129da4) && rect(grid(list)) == g.list &&
              c.u8(grid(list) + 0xbb1) == unsigned(g.visible_rows), "the list table is not the geometry's");
        int header = -1, buttons = -1, status = -1, field = -1;
        for (unsigned i = 0; i < c.u16(display + 0x129da4); ++i) {
            const auto box = rect(grid(i));
            if (box == g.header && c.u8(grid(i) + 0xbb0) == (g.compact ? 2 : 4)) header = int(i);
            if (box == g.buttons && c.u8(grid(i) + 0xbb0) == 2) buttons = int(i);
            if (status_line && box == g.status) status = int(i);
            if (save && box == ScreenRect{g.label.left, g.label.top, g.field.right, g.field.bottom} && c.u8(grid(i) + 0xbb0) == 2) field = int(i);
        }
        check(header >= 0 && buttons >= 0 && (!status_line || status >= 0) && (!save || field >= 0), "a part of the dialog is missing");
        unsigned rows = 0, header_cells = 0;
        int cancel = -1, primary = -1, editor = -1;
        for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i) {
            const auto owner = c.i16(control(i) + 0x72);
            if (owner == int(list) && c.u32(control(i) + 8) == 30301) ++rows;
            if (owner == header) ++header_cells;
            if (owner == buttons && c.u32(control(i) + 8) == 3) cancel = int(i);
            if (owner == buttons && c.u32(control(i) + 8) == 4) primary = int(i);
            if (c.u32(control(i) + 12) == 0x18) editor = int(i);
        }
        check(rows == files_count * 4, "a save is not four row cells (four columns, or two lines of two): " + std::to_string(rows) +
              " cells, list rows " + std::to_string(c.u8(grid(list) + 0xbb1)) + " columns " + std::to_string(c.u8(grid(list) + 0xbb0)));
        check(header_cells == (g.compact ? 2u : 4u), "the header row lacks its titles");
        check(cancel >= 0 && primary >= 0 && cancel < primary && (!save || editor >= 0), "Cancel, the primary button or the field is missing");
        const auto hit = [&](unsigned index) {
            const auto box = rect(control(index) + 0x10);
            c.put32(c.toc(-0x5c10), (box.left + box.right) / 2); c.put32(c.toc(-0x5c14), (box.top + box.bottom) / 2);
            c.put8(c.toc(-0x7bac), 1); c.put8(c.toc(-0x5c0c), 0);
            c.put8(c.toc(-0x74b0), 0); c.put32(c.toc(-0x5c1c), 0);
            return std::int16_t(invoke(c.u8(display) == 1 ? 0x1071aa10 : 0x1071a280, {display}));
        };
        check(hit(unsigned(cancel)) == cancel && hit(unsigned(primary)) == primary, "the picker misses Cancel or the primary button");
        const auto status_text = [&] {
            for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i)
                if (c.i16(control(i) + 0x72) == status) return string_at(control(i) + 0x78);
            return std::string();
        };
        if (status_line && files_count && mode != 0) {
            // Pick the second save shown: its name goes to the buffer, the rebuilt status names it.
            unsigned picked = 0, seen = 0;
            for (unsigned i = 0; i < c.u16(display + 0x129da6) && !picked; ++i)
                if (c.i16(control(i) + 0x72) == int(list) && c.u32(control(i) + 8) == 30301 && c.u32(control(i) + 0x24) == unsigned(g.lines_per_save) &&
                    c.u32(control(i) + 0x20) == 0 && ++seen) picked = i;
            if (files_count > 1) {
                check(picked && hit(picked) == std::int16_t(picked), "the picker misses a save's row");
                check(std::int32_t(invoke(0x100ee9d0, {picked})) == -11, "picking a save did not ask for the ordinary redraw");
                const auto chosen = string_at(name);
                check(!chosen.empty(), "picking a save left the name empty");
                build();
                const auto line = status_text();
                check(line.find("\"" + chosen + "\"") != std::string::npos, "the status line does not name the picked save: '" + line + "'");
            }
        }
        // Drawn, the browser's surfaces (header, list, details, Save's input box) reach the rectangle fill (0x1076a580)
        // with the translucent bit, the buttons without it. The rows paint no fill of their own.
        if (files_count == 12) {
            static std::vector<std::uint32_t> fills;
            fills.clear();
            const auto saved_probe = native_drawing_boundary_probe;
            native_drawing_boundary_probe = [](State& state, std::uint32_t pc) {
                if (pc == 0x1076a580) fills.push_back(state.r<4>(4 * 8));
            };
            invoke(0x10718fc0, {display, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu});
            native_drawing_boundary_probe = saved_probe;
            unsigned tagged = 0, plain = 0;
            for (const auto colour : fills) ((colour & 0xffff) & 0x8000 ? tagged : plain) += 1;
            check(tagged >= (save ? 4u : 3u) && plain >= 1, "the surfaces did not reach the fill translucent (" + std::to_string(tagged) +
                  " tagged, " + std::to_string(plain) + " plain of " + std::to_string(fills.size()) + ")");
        }
        // Cancel answers the dialog's parent, as the original's (found again: a rebuild renumbers the controls).
        for (unsigned i = 0; i < c.u16(display + 0x129da6); ++i)
            if (c.u32(control(i) + 8) == 3) cancel = int(i);
        check(hit(unsigned(cancel)) == cancel, "the picker misses Cancel after a rebuild");
        const auto result = std::int32_t(invoke(0x100ee9d0, {unsigned(cancel)}));
        check(result == -9 && c.u32(ui + 0x2581a0) == 5 && !c.u32(ui + 0x2581a4) && files.opened == 0, "Cancel did not close the dialog alone");
        check(random_state(s) == rng_built, "picks, the status line or Cancel drew from the RNG");
        if (files_count == 3) check(rng_built == classic.rng,
                                    "the browser's build draws from the RNG unlike the classic dialog's");
        check(c.u32(ui + 4) == staff, "the browser changed the active manager");
        if (staff) {
            const auto now = s.memory.copy_out(staff, 0x70);
            std::string diff;
            for (unsigned k = 0; k < now.size(); ++k) if (now[k] != staff_bytes[k]) diff += " +" + std::to_string(k);
            check(diff.empty(), "the browser changed the human's record at" + diff);
        }
        // New Screens Off: the original's preset name and the classic grids.
        if (mode == 1 && files_count == 0 && canvas == GuiCanvas{800,600}) {
            check(classic.name == "Jogador" && !classic.adaptive, "Save with New Screens Off lost the original's preset name");
        }
    }
    initialize_new_screens();
    if (start) std::cout << "Start menu browser passed Load and Delete with no manager\n";
    else std::cout << "Saved-game browser: structure, default name, picks, status, Cancel/OK routing and Off fallback passed\n";
}

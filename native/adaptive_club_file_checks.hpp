// CLUB_SCREENS, FILE_SCREENS and person-menu screens of the third round of New Screens (see docs/cpp-rewrites.md).
// Needs TransferScene (adaptive_transfer_status_checks.hpp) and paged_screen_fixture (adaptive_paged_checks.hpp).
inline std::string club_file_text(TransferScene& t, unsigned i) {
    std::string out;
    for (unsigned k = 0; k < 110; ++k) { const auto ch = t.c.u8(t.control(i) + 0x78 + k); if (!ch) break; out.push_back(ch >= 32 && ch < 127 ? char(ch) : '?'); }
    return out;
}
inline void club_file_dump(TransferScene& t, const char* label) {
    std::printf("== %s builder %08x grids %u controls %u\n", label, t.builder(), t.grids(), t.controls());
    for (unsigned g = 0; g < t.grids(); ++g) {
        const auto r = t.rect(t.grid(g));
        std::printf("grid %u rect %d,%d-%d,%d cols %u rows %u [", g, r.left, r.top, r.right, r.bottom, t.c.u8(t.grid(g) + 0xbb0), t.c.u8(t.grid(g) + 0xbb1));
        for (unsigned k = 0; k < t.c.u8(t.grid(g) + 0xbb0) && t.c.u8(t.grid(g) + 0xbb0) > 1; ++k) std::printf(" %d-%d", t.c.i32(t.grid(g) + 0x1c + k * 4), t.c.i32(t.grid(g) + 0x10c + k * 4));
        std::printf(" ]\n");
    }
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i); const auto r = t.rect(at + 0x10);
        if (t.grids() > 19 && t.c.i16(at + 0x72) > 1 && t.c.i16(at + 0x72) < 19) continue;
        std::printf("ctl %u act %x own %d row %u col %u rect %d,%d-%d,%d x %d-%d y %d-%d '%s'\n", i, t.c.u32(at + 8), t.c.i16(at + 0x72), t.c.u32(at + 0x24), t.c.u32(at + 0x20),
                    r.left, r.top, r.right, r.bottom, t.c.i32(at + 0x28), t.c.i32(at + 0x2c), t.c.i32(at + 0x30), t.c.i32(at + 0x34), club_file_text(t, i).c_str());
    }
}
// The saved game's Info screen reads the file's header (one word and then 0xf74 bytes): the check's platform has no save, so the
// calls the builder makes into the file library answer with an empty header, as the load-browser check does for the browser.
struct SaveInfoFile {
    bool (*previous)(State&) = nullptr;
    static inline unsigned opened = 0;
    static bool probe(State& s) {
        guest::Cpu c(s);
        if (c.lr() < 0x100ef840 || c.lr() >= 0x100f0530) return false;
        switch (s.pc) {
        case 0x107475b0: ++opened; c.set(3, 0x12345678); break;
        case 0x10747a80:
            if (c.r(4) == 4) c.put32(c.r(3), 0x3e027);
            else for (unsigned i = 0; i < c.r(4) * c.r(5); ++i) c.put8(c.r(3) + i, 0);
            c.set(3, 1); break;
        case 0x10747900: c.put32(c.r(3), 0); c.set(3, 0); break;
        default: return false;
        }
        s.pc = c.lr(); return true;
    }
    SaveInfoFile() : previous(dispatch_probe) { opened = 0; dispatch_probe = probe; }
    ~SaveInfoFile() { dispatch_probe = previous; }
};
void club_file_probe(const char* path, const char* what) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(false);
    TransferScene t(path, temp.path);
    const std::string_view mode = what;
    if (mode == "nation-clubs") {
        const auto link = allocate(t.s, 8, true);
        t.c.put32(link, t.managed); t.c.put32(link + 4, t.c.u32(t.managed + 0x2c));
        t.invoke(0x100464b0, {link});
    }
    else if (mode == "staff-choice") {
        const auto base = t.c.u32(t.c.toc(-0x7be0));
        const auto first = allocate(t.s, 8, true), second = first + 4;
        t.c.put32(first, (t.person - base) / 0x70); t.c.put32(second, (t.c.u32(t.managed + 0x190) - base) / 0x70);
        t.invoke(0x106b6ed0, {first, second});
    }
    else if (mode == "ask-staff") {
        unsigned staff = t.c.u32(t.managed + 0x94);
        for (unsigned k = 0; k < 5 && !staff; ++k) staff = t.c.u32(t.managed + 0x160 + k * 4);
        std::printf("staff %08x slot94 %08x\n", staff, t.c.u32(t.managed + 0x94));
        t.invoke(0x106bbe80, {t.person, staff});
    }
    else if (mode == "friendly-news") {
        const auto record = allocate(t.s, 0x40, true);
        unsigned other = 0, third = 0;
        const auto clubs = t.c.u32(t.c.toc(-0x7be8));
        for (unsigned k = 0; k < t.c.u32(t.c.toc(-0x7b50)) && !third; ++k) { const auto club = clubs + k * 0x248; if (club == t.managed) continue; (other ? third : other) = club; }
        t.c.put32(record + 0xc, t.managed); t.c.put32(record + 0x10, other); t.c.put32(record + 0x14, third);
        t.invoke(0x1073e4b0, {t.manager, t.c.toc(-0x58b4), t.c.toc(-0x58b8), 1, 0, 0});
        t.set_value(0, t.instance); t.set_value(1, 0); t.set_value(2, record);
    }
    else if (mode == "offer-details") {
        unsigned other = 0;
        const auto clubs = t.c.u32(t.c.toc(-0x7be8));
        for (unsigned k = 0; k < t.c.u32(t.c.toc(-0x7b50)) && !other; ++k) if (clubs + k * 0x248 != t.managed && t.c.u32(clubs + k * 0x248 + 0x30) == t.c.u32(t.managed + 0x30)) other = clubs + k * 0x248;
        const auto offer = allocate(t.s, 0x54, true);
        t.invoke(0x10411ea0, {offer, t.person, other, 0, 0xffffffffu, 1});
        t.c.put32(offer + 0x28, 0xffffffffu); t.c.put32(offer + 0x2c, 0);
        t.invoke(0x100546e0, {offer});
    }
    else if (mode == "save-info") {
        SaveInfoFile files;
        const auto name = allocate(t.s, 64, true);
        const std::string text = "Fixture_0";
        for (std::size_t i = 0; i <= text.size(); ++i) t.c.put8(name + unsigned(i), i < text.size() ? std::uint8_t(text[i]) : 0);
        t.invoke(0x100ef7d0, {name});
        t.rebuild({800, 600});
        club_file_dump(t, what);
        return;
    }
    else if (mode == "menubar-421") t.invoke(0x102aa430, {});
    else if (mode == "note") { const auto r = t.invoke(0x107014a0, {t.person}); std::printf("note opener returned %08x builder %08x\n", r, t.builder()); }
    t.rebuild({800, 600});
    club_file_dump(t, what);
}

// Choose Club of the friendly tour (0x100465c0, opener 0x100464b0 with a link holding the club and the nation): the
// managed club's own nation (more clubs than the table shows, so a scrollbar), and the nation with the fewest clubs.
inline unsigned friendly_nation(TransferScene& t, bool fewest) {
    std::map<unsigned, unsigned> counts;
    const auto clubs = t.c.u32(t.c.toc(-0x7be8));
    for (unsigned k = 0; k < t.c.u32(t.c.toc(-0x7b50)); ++k) ++counts[t.c.u32(clubs + k * 0x248 + 0x2c)];
    unsigned best = t.c.u32(t.managed + 0x2c);
    if (fewest) for (const auto& [nation, count] : counts) if (nation && count > 1 && (best == t.c.u32(t.managed + 0x2c) || count < counts[best])) best = nation;
    return best;
}
inline void friendly_clubs_open(TransferScene& t, bool fewest) {
    const auto link = allocate(t.s, 8, true);
    t.c.put32(link, t.managed); t.c.put32(link + 4, friendly_nation(t, fewest));
    t.invoke(0x100464b0, {link});
    t.rebuild({801, 601});
}
void friendly_clubs_builder(const char* path) {
    paged_screen_fixture(path, "Friendly clubs", 0x100465c0, ScreenRect{110, 145, 780, 535}, false, {
        {"own nation", [](TransferScene& t) { friendly_clubs_open(t, false); }},
        {"smallest nation", [](TransferScene& t) { friendly_clubs_open(t, true); }},
    }, [](TransferScene& t) {
        const auto instance = t.c.u32(t.manager + 4); t.c.put32(t.manager + 4, 0);
        require(!adaptive_screen_available(t.s, 0x100465c0), "Friendly clubs gate accepted a missing instance");
        t.c.put32(t.manager + 4, instance);
    }, {}, PagedOptions{2, false, 1});
}

// The person menu's report requests (message_screen_layout.cpp, layout_report_request): the medical report (0x106b6f70, opener
// 0x106b6ed0 with the patient and the physio found at the club), the fitness coach's report (0x106bc020, opener 0x106bbe80 with the
// patient and a staff member whose club's coaches are listed) and Create Note (0x10701690, opener 0x107014a0 with the person). Each
// stacks a seven-column message grid with a three- (and two-) column grid of choices over the same rectangle, plus a footer of two or
// three buttons and, for the coaches, a "Select all" button above the panel. Built with New Screens off and on at six canvases; the
// adaptive run keeps every control, action, record and RNG draw and moves them as one panel.
struct ReportShape { int message = -1, footer = -1; std::vector<unsigned> layers, footer_controls, headers; };
// The shape of the screen as the builder made it: `old` is the display image taken before the layout pass.
inline ReportShape report_shape(TransferScene& t, const std::vector<std::uint8_t>& old) {
    ReportShape r;
    const auto word = [&](unsigned at) { return display_word(old, at); };
    ScreenRect message_box{};
    for (unsigned i = 0; i < t.grids(); ++i) {
        const unsigned at = 4 + i * 0xbf0;
        const ScreenRect box{word(at), word(at + 4), word(at + 8), word(at + 12)};
        const auto columns = old[at + 0xbb0];
        if ((box == ScreenRect{110, 140, 780, 545} || box == ScreenRect{110, 155, 780, 545}) && (columns == 7 || columns == 1)) { r.message = int(i); message_box = box; }
        if (box == ScreenRect{100, 555, 790, 590} && old[at + 0xbb1] == 1) r.footer = int(i);
    }
    for (unsigned i = 0; i < t.grids(); ++i) {
        const unsigned at = 4 + i * 0xbf0;
        const ScreenRect box{word(at), word(at + 4), word(at + 8), word(at + 12)};
        if (int(i) != r.message && r.message >= 0 && box == message_box) r.layers.push_back(i);
    }
    for (unsigned i = 0; i < t.controls(); ++i) {
        const unsigned at = 0xba864 + i * 0x17c;
        const int owner = std::int16_t(word(at + 0x70) & 0xffff);
        const ScreenRect box{word(at + 0x10), word(at + 0x14), word(at + 0x18), word(at + 0x1c)};
        if (r.footer >= 0 && owner == r.footer) r.footer_controls.push_back(i);
        else if (owner < 0 && box.top >= 125 && box.bottom <= 155 && box.left >= 110 && box.right <= 780 && box.width() < 400 && word(at + 8)) r.headers.push_back(i);
    }
    return r;
}
// Every property the layout promises, read from the guest after it ran. `old` is the display image from before.
inline void verify_report(TransferScene& t, GuiCanvas size, const ReportShape& before, const std::vector<std::uint8_t>& old, ScreenRect classic) {
    auto& c = t.c;
    const ScreenLayout shell{size};
    const auto panel = t.rect(t.grid(unsigned(before.message)));
    require(panel != classic, "Report recipe did not run");
    require(std::abs((panel.left + panel.right) - (shell.title().left + shell.title().right)) <= 2, "Report panel is not centered under the title bars");
    require(panel.left >= 110 && panel.width() <= 800 && panel.right <= size.width - 10 && panel.top >= classic.top && panel.bottom < size.height - 10, "Report panel outside the content area");
    for (const auto layer : before.layers) require(t.rect(t.grid(layer)) == panel, "A grid of the report was left behind its panel");
    // The rows move together: one offset for every control of the panel, whatever grid owns it.
    unsigned first = 99, last = 0;
    std::optional<int> delta;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i); const int owner = c.i16(at + 0x72);
        const bool ours = owner == before.message || std::find(before.layers.begin(), before.layers.end(), unsigned(owner)) != before.layers.end();
        if (!ours) continue;
        const unsigned at_old = 0xba864 + i * 0x17c;
        const int old_row = display_word(old, at_old + 0x24), shift = int(c.u32(at + 0x24)) - old_row;
        if (!delta) delta = shift;
        require(shift == *delta, "Report rows did not move together");
        first = std::min(first, unsigned(old_row)); last = std::max(last, unsigned(old_row));
        const auto box = t.rect(at + 0x10);
        require(box.left >= panel.left && box.right <= panel.right && box.top >= panel.top && box.bottom <= panel.bottom, "Report control outside its panel");
        require(box.height() >= 14, "Report row squeezed out");
        // Text and links with measured bounds keep their width and carry with the panel's center.
        const int old_left = display_word(old, at_old + 0x28), old_right = display_word(old, at_old + 0x2c);
        if (old_left && old_right && owner == before.message) {
            require(c.i32(at + 0x2c) - c.i32(at + 0x28) == old_right - old_left, "Report text changed width");
            require(std::abs((c.i32(at + 0x28) + c.i32(at + 0x2c)) - (old_left + old_right) - (panel.left + panel.right - 110 - 780)) <= 2, "Report text is not carried with the panel");
        }
    }
    require(first <= last && delta, "Report has no rows");
    const int rows_needed = int(std::max(last - first + 3, 5u));
    require(panel.height() <= rows_needed * 28 + 16 && panel.height() >= rows_needed * 21 + 16 &&
            (panel.height() == rows_needed * 28 + 16 || rows_needed * 28 + 16 + 45 > shell.content(classic.top).height()), "Report panel not bounded to its rows");
    // The columns of each grid: one rectangle per column, in order, none overlapping within a row.
    for (const auto grid : [&] { auto all = before.layers; all.push_back(unsigned(before.message)); return all; }()) {
        std::map<unsigned, std::pair<int, int>> columns;
        for (unsigned i = 0; i < t.controls(); ++i) {
            const auto at = t.control(i);
            if (c.i16(at + 0x72) != int(grid) || (c.i32(at + 0x28) && c.i32(at + 0x2c))) continue;
            const auto box = t.rect(at + 0x10);
            const auto [it, inserted] = columns.try_emplace(c.u32(at + 0x20), std::pair{box.left, box.right});
            require(inserted || it->second == std::pair{box.left, box.right}, "Cells of one column differ");
        }
        int previous = -1;
        for (const auto& [column, span] : columns) { require(span.first >= previous, "Report columns overlap or are out of order"); previous = span.second; }
    }
    // A button above the panel ("Select all") stays as far above it as before, on its original side.
    for (const auto i : before.headers) {
        const auto at = t.control(i); const unsigned at_old = 0xba864 + i * 0x17c;
        const ScreenRect was{display_word(old, at_old + 0x10), display_word(old, at_old + 0x14), display_word(old, at_old + 0x18), display_word(old, at_old + 0x1c)}, now = t.rect(at + 0x10);
        require(now.width() == was.width() && now.height() == was.height() && now.top - panel.top == was.top - classic.top, "Report header button resized or lost its place above the panel");
        require(was.left >= (110 + 780) / 2 ? now.right == panel.right : now.left == panel.left, "Report header button does not follow its panel edge");
        if (display_word(old, at_old + 0x28) == was.left) require(c.i32(at + 0x28) == now.left && c.i32(at + 0x2c) == now.right, "Report header button text bounds stayed behind");
    }
    // Buttons, Back included: one row, equal size, inside the panel's bounds, right-aligned to it, under it.
    int right_edge = -1;
    const auto first_box = t.rect(t.control(before.footer_controls.front()) + 0x10);
    for (const auto i : before.footer_controls) {
        const auto box = t.rect(t.control(i) + 0x10);
        require(box.top == first_box.top && box.bottom == first_box.bottom && std::abs(box.width() - first_box.width()) <= 2 && box.width() >= 60, "Report buttons are not one equal row");
        require(box.left >= panel.left && box.right <= panel.right, "Report button outside the panel's bounds");
        right_edge = std::max(right_edge, box.right);
    }
    require(right_edge == panel.right && first_box.top >= panel.bottom && first_box.bottom <= size.height - 10, "Report buttons not right-aligned under the panel");
    for (const auto i : before.footer_controls) for (const auto j : before.footer_controls)
        if (i < j) { const auto a = t.rect(t.control(i) + 0x10), b = t.rect(t.control(j) + 0x10); require(a.right <= b.left || b.right <= a.left, "Report buttons overlap"); }
}
void report_requests_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    constexpr unsigned scenarios = 5;
    const char* names[scenarios]{"medical report (three physios)", "medical report (one physio)", "fitness coach report (coaches, one chosen)", "fitness coach report (none chosen)", "create note"};
    const unsigned builders[scenarios]{0x106b6f70, 0x106b6f70, 0x106bc020, 0x106bc020, 0x10701690};
    for (unsigned scenario = 0; scenario < scenarios; ++scenario) {
        std::vector<std::uint8_t> baseline;
        std::vector<int> baseline_picks;
        for (bool adaptive : {false, true}) {
            try {
                select_new_screens(adaptive);
                TransferScene t(path, temp.path);
                auto& c = t.c;
                t.rows_may_move = true;
                switch (scenario) {
                case 0: case 1: {
                    if (scenario == 1) { c.put32(t.managed + 0x194, 0); c.put32(t.managed + 0x198, 0); }
                    t.invoke(0x106b6ed0, {t.person, c.u32(t.managed + 0x190)});
                    break;
                }
                case 2: case 3: t.invoke(0x106bbe80, {t.person, scenario == 2 ? c.u32(t.managed + 0x94) : t.person}); break;
                default: t.invoke(0x107014a0, {t.person}); break;
                }
                require(t.builder() == builders[scenario], "Report request did not open through its original opener");
                bool on = adaptive;
                ReportShape before;
                std::vector<std::uint8_t> old;
                ScreenRect classic{};
                // A control the original picker cannot reach (the note's edit field answers -1) stays unreachable; every other one stays reachable.
                const auto pick = [&] {
                    const auto& r = before;
                    std::vector<int> picks;
                    for (unsigned i = 0; i < t.controls(); ++i) {
                        const int owner = c.i16(t.control(i) + 0x72);
                        const bool ours = owner == r.message || std::find(r.layers.begin(), r.layers.end(), unsigned(owner)) != r.layers.end() || owner == r.footer;
                        if (ours && c.u32(t.control(i) + 8) && t.enabled(i)) picks.push_back(t.hit(i) == int(i) ? 1 : 0);
                    }
                    if (baseline_picks.empty()) baseline_picks = picks;
                    require(picks == baseline_picks, "Report picker missed an original control");
                };
                const auto build = [&](GuiCanvas size) {
                    t.check_gate(on, "Report gate disagrees with preference");
                    t.rebuild(size);
                    old = t.layout([&] { return t.records(); }, "Report request");
                    before = report_shape(t, old);
                    require(before.message >= 0 && before.footer >= 0 && (scenario == 1 || !before.layers.empty()), "Original report panels absent");
                    classic = {display_word(old, 4 + unsigned(before.message) * 0xbf0), display_word(old, 8 + unsigned(before.message) * 0xbf0), display_word(old, 12 + unsigned(before.message) * 0xbf0), display_word(old, 16 + unsigned(before.message) * 0xbf0)};
                    if (!on || size.original()) { require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Legacy report request changed"); pick(); return; }
                    {   // A panel whose rows cannot keep about 21 pixels on this canvas stays as the builder made it.
                        unsigned first = 99, last = 0;
                        for (unsigned i = 0; i < t.controls(); ++i) {
                            const int owner = std::int16_t(display_word(old, 0xba864 + i * 0x17c + 0x70) & 0xffff);
                            if (owner == before.message || std::find(before.layers.begin(), before.layers.end(), unsigned(owner)) != before.layers.end()) {
                                const auto row = unsigned(display_word(old, 0xba864 + i * 0x17c + 0x24)); first = std::min(first, row); last = std::max(last, row);
                            }
                        }
                        const int count = int(std::max(last - first + 3, 5u));
                        const ScreenLayout shell{size};
                        if (count > 30 || (shell.content(classic.top).height() - 16 - 45) / count < 21) {
                            require(t.s.memory.copy_out(t.display, 0x129da8) == old, "A report too long for the canvas was not left as built");
                            pick(); return;
                        }
                    }
                    verify_report(t, size, before, old, classic);
                    pick();
                };
                const GuiCanvas canvas = adaptive ? GuiCanvas{1360, 786} : GuiCanvas{800, 600};
                build(canvas);
                if (adaptive) {
                    for (const auto size : {GuiCanvas{800, 600}, {801, 601}, {800, 900}, {1440, 600}, {3200, 1800}, {1280, 900}, canvas}) build(size);
                    std::vector<std::uint8_t> boxes, again;
                    const auto sample = [&](std::vector<std::uint8_t>& out) { out.clear(); for (unsigned k = 0; k < t.controls(); ++k) { const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end()); } };
                    sample(boxes);
                    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
                    sample(again);
                    require(again == boxes, "Report redraw lost the layout's control bounds");
                    // Mutants: each geometric promise, broken in the guest, must be refused by the same checker.
                    const auto check = [&] { verify_report(t, canvas, before, old, classic); };
                    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto refused = [&](const char* mutant) {
                        require_rejected(check, mutant);
                        t.s.memory.copy_in(t.display, saved);
                    };
                    check();
                    {   // the panel stays at its classic rectangle
                        const auto grid = t.grid(unsigned(before.message));
                        c.put32(grid, classic.left); c.put32(grid + 4, classic.top); c.put32(grid + 8, classic.right); c.put32(grid + 12, classic.bottom);
                        refused("panel left at classic coordinates");
                    }
                    if (!before.layers.empty()) {   // a stacked grid stays behind
                        const auto grid = t.grid(before.layers.front());
                        c.put32(grid, classic.left); c.put32(grid + 4, classic.top); c.put32(grid + 8, classic.right); c.put32(grid + 12, classic.bottom);
                        refused("stacked grid left behind");
                    }
                    if (!before.layers.empty()) {   // one control of a stacked grid moves a row on its own
                        bool done = false;
                        for (unsigned k = 0; k < t.controls() && !done; ++k) {
                            const auto at = t.control(k);
                            if (c.i16(at + 0x72) != int(before.layers.front())) continue;
                            c.put32(at + 0x24, c.u32(at + 0x24) + 1); done = true;
                        }
                        require(done, "Report fixture found no stacked control to mutate");
                        refused("rows moved apart");
                    }
                    {   // the last button drifts right
                        const auto at = t.control(before.footer_controls.back());
                        c.put32(at + 0x10, c.i32(at + 0x10) + 5); c.put32(at + 0x18, c.i32(at + 0x18) + 5);
                        refused("button drifted");
                    }
                    for (const auto i : before.headers) {   // the "Select all" button goes back to its classic place
                        const auto at = t.control(i); const unsigned at_old = 0xba864 + i * 0x17c;
                        c.put32(at + 0x10, display_word(old, at_old + 0x10)); c.put32(at + 0x18, display_word(old, at_old + 0x18));
                        c.put32(at + 0x14, display_word(old, at_old + 0x14)); c.put32(at + 0x1c, display_word(old, at_old + 0x1c));
                        refused("header button left at classic coordinates");
                        break;
                    }
                    {   // a message line leaves the panel's center
                        bool done = false;
                        for (unsigned k = 0; k < t.controls() && !done; ++k) {
                            const auto at = t.control(k);
                            if (c.i16(at + 0x72) != before.message || !c.i32(at + 0x28) || !c.i32(at + 0x2c)) continue;
                            c.put32(at + 0x28, c.i32(at + 0x28) + 30); c.put32(at + 0x2c, c.i32(at + 0x2c) + 30); done = true;
                        }
                        require(done, "Report fixture found no text to mutate");
                        refused("text off the panel's center");
                    }
                    check();
                    on = false; select_new_screens(false); build(canvas);
                }
                // Dismissal through the original Cancel (the footer's first button): same result and RNG with and without the layout.
                std::vector<std::uint8_t> outcome;
                const auto first_action = c.u32(t.control(before.footer_controls.front()) + 8);
                const int back = t.find(first_action);
                require(back >= 0 && t.hit(back) == back, "Report Cancel button missing");
                const auto saved = t.records();
                const auto result = std::int32_t(t.invoke(c.u32(c.u32(t.history() + 8)), {unsigned(back)}));
                require(t.records() == saved, "Report dismissal changed records");
                for (unsigned shift : {24u, 16u, 8u, 0u}) outcome.push_back(std::uint32_t(result) >> shift);
                if (!adaptive) baseline = outcome;
                else require(outcome == baseline, "Adaptive report request changed the original command outcome");
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string("Report request ") + names[scenario] + (adaptive ? " adaptive: " : " original: ") + e.what());
            }
        }
        std::cout << "report request " << scenario << " (" << names[scenario] << "): panel geometry, original input, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

// Add Player to Proposal (0x10054810, opener 0x100546e0 with the offer): opened for an offer of another club of the managed club's nation
// for the managed club's player. The shared paged-table checks cover the table, the toolbar controls and the footer; the extra
// checks below cover what only this screen has: the View/Sort menus' grid keeps the panel's left edge and the subtitle's grid
// follows the canvas, its text staying centered in it.
inline void proposal_players_open(TransferScene& t) {
    unsigned other = 0;
    const auto clubs = t.c.u32(t.c.toc(-0x7be8));
    for (unsigned k = 0; k < t.c.u32(t.c.toc(-0x7b50)) && !other; ++k) if (clubs + k * 0x248 != t.managed && t.c.u32(clubs + k * 0x248 + 0x30) == t.c.u32(t.managed + 0x30)) other = clubs + k * 0x248;
    require(other, "Proposal players fixture needs a second club");
    const auto offer = allocate(t.s, 0x54, true);
    t.invoke(0x10411ea0, {offer, t.person, other, 0, 0xffffffffu, 1});
    t.c.put32(offer + 0x28, 0xffffffffu); t.c.put32(offer + 0x2c, 0);
    t.invoke(0x100546e0, {offer});
    t.rebuild({801, 601});
}
void proposal_players_builder(const char* path) {
    paged_screen_fixture(path, "Proposal players", 0x10054810, ScreenRect{110, 210, 780, 535}, false, {
        {"squad of the other club", [](TransferScene& t) { proposal_players_open(t); }},
    }, [](TransferScene& t) {
        const auto instance = t.c.u32(t.manager + 4); t.c.put32(t.manager + 4, 0);
        require(!adaptive_screen_available(t.s, 0x10054810), "Proposal players gate accepted a missing instance");
        t.c.put32(t.manager + 4, instance);
    }, {}, PagedOptions{2, false, 3});
    // The menus' grid and the subtitle's grid.
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(true);
    TransferScene t(path, temp.path);
    proposal_players_open(t);
    const auto find = [&](ScreenRect box, unsigned columns) {
        for (unsigned i = 0; i < t.grids(); ++i) if (t.rect(t.grid(i)) == box && t.c.u8(t.grid(i) + 0xbb0) == columns) return int(i);
        return -1;
    };
    for (const auto size : transfer_canvases()) {
        t.rebuild(size);
        require(find({110, 145, 360, 165}, 2) >= 0 && find({100, 80, 790, 125}, 1) >= 0, "Proposal players: the classic menus or subtitle grid is missing");
        t.invoke(0x10719560, {t.display, 1, 0}); t.invoke(0x10054810, {});
        for (unsigned i = 0; i < t.grids(); ++i) { t.invoke(0x10714630, {t.grid(i)}); t.invoke(0x10714110, {t.grid(i), 0}); }
        const auto before = t.s.memory.copy_out(t.display, 0x129da8);
        layout_built_screen(t.s, t.display, 0x10054810);
        if (size.original()) { require(t.s.memory.copy_out(t.display, 0x129da8) == before, "Legacy proposal players changed"); continue; }
        int table = -1;
        for (unsigned i = 0; i < t.grids(); ++i) if (t.c.u8(t.grid(i) + 0xbb0) == 8) table = int(i);
        require(table >= 0, "Proposal players: table missing");
        const auto panel = t.rect(t.grid(unsigned(table)));
        const ScreenLayout shell{size};
        int menus = -1, subtitle = -1;
        for (unsigned i = 0; i < t.grids(); ++i) {
            const auto box = t.rect(t.grid(i));
            if (t.c.u8(t.grid(i) + 0xbb0) == 2 && box.top == 145 && box.bottom == 165 && box.width() == 250) menus = int(i);
            if (t.c.u8(t.grid(i) + 0xbb0) == 1 && box.top == 80 && box.bottom == 125) subtitle = int(i);
        }
        require(menus >= 0 && subtitle >= 0, "Proposal players: menus or subtitle grid lost");
        require(t.rect(t.grid(unsigned(menus))).left == panel.left, "Proposal players: the menus do not follow the panel's left edge");
        require(t.rect(t.grid(unsigned(subtitle))) == shell.subtitle(), "Proposal players: the subtitle does not follow the canvas");
        for (unsigned i = 0; i < t.controls(); ++i) {
            const auto at = t.control(i);
            if (t.c.i16(at + 0x72) != subtitle || !t.c.i32(at + 0x28)) continue;
            const auto box = shell.subtitle();
            require(std::abs(t.c.i32(at + 0x28) + t.c.i32(at + 0x2c) - box.left - box.right) <= 2, "Proposal players: the subtitle text left its center");
        }
        // A mutant: the menus stay at the classic place.
        const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
        const auto grid = t.grid(unsigned(menus));
        t.c.put32(grid, 110); t.c.put32(grid + 8, 360);
        bool rejected = panel.left == 110;
        if (!rejected) try { require(t.rect(t.grid(unsigned(menus))).left == panel.left, "x"); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "Proposal players checker accepted a menu grid left behind");
        t.s.memory.copy_in(t.display, saved);
    }
    initialize_new_screens();
    std::cout << "Proposal players: menus grid and subtitle follow the panel and the canvas" << std::endl;
}

// The saved game's Info screen (0x100ef840, opener 0x100ef7d0 with the file name; the Load/Save browser's Info button): a frame, an
// Ok button and the file's details over a backdrop that fills the window. It moves whole to the middle of the canvas and the backdrop
// grows to the canvas (centered_dialog_layout.cpp). Opened without a career too, as the start screen's Load opens it. The check
// platform has no save, so the file library calls answer an empty header (SaveInfoFile).
void save_info_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    for (const bool career : {true, false}) {
        std::vector<std::uint8_t> baseline;
        for (bool adaptive : {false, true}) {
            try {
                select_new_screens(adaptive);
                TransferScene t(path, temp.path);
                SaveInfoFile files;
                auto& c = t.c;
                if (!career) c.put32(t.manager + 4, 0);
                const auto name = allocate(t.s, 64, true);
                const std::string text = "Fixture_0";
                for (std::size_t i = 0; i <= text.size(); ++i) c.put8(name + unsigned(i), i < text.size() ? std::uint8_t(text[i]) : 0);
                t.invoke(0x100ef7d0, {name});
                require(t.builder() == 0x100ef840 && files.opened == 0, "Saved game Info did not open through its original opener");
                bool on = adaptive;
                const auto records = [&] { return t.records(); };
                const auto pick = [&] {
                    for (unsigned i = 0; i < t.controls(); ++i) {
                        if (!c.u32(t.control(i) + 8) || !t.enabled(i)) continue;
                        const auto box = t.rect(t.control(i) + 0x10);
                        if (box.right <= box.left) continue;
                        require(t.hit(i) == int(i), "Saved game Info picker missed an original control");
                    }
                };
                std::vector<std::uint8_t> old;
                const auto build = [&](GuiCanvas size) {
                    require(adaptive_screen_available(t.s, 0x100ef840) == on, "Saved game Info gate disagrees with preference");
                    t.rebuild(size);
                    old = t.layout(records, "Saved game Info");
                    if (!on || size.original()) { require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Legacy saved game Info changed"); pick(); return; }
                    verify_centered_dialog(t, size, old, "Saved game Info", true);
                    pick();
                };
                const GuiCanvas canvas = adaptive ? GuiCanvas{1280, 900} : GuiCanvas{800, 600};
                build(canvas);
                if (adaptive) {
                    for (const auto size : transfer_canvases()) build(size);
                    build(canvas);
                    std::vector<std::uint8_t> boxes, again;
                    const auto sample = [&](std::vector<std::uint8_t>& out) {
                        out.clear();
                        for (unsigned k = 0; k < t.controls(); ++k) { const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end()); }
                    };
                    sample(boxes);
                    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
                    sample(again);
                    require(again == boxes, "Saved game Info redraw lost the layout's control bounds");
                    const auto verify = [&] { verify_centered_dialog(t, canvas, old, "Saved game Info", true); };
                    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
                    verify();
                    {   // the backdrop stays at the classic window
                        c.put32(t.grid(0) + 8, 799); c.put32(t.grid(0) + 12, 599);
                        require_rejected(verify, "backdrop left at the classic window"); restore();
                    }
                    {   // the frame stays at its classic place
                        c.put32(t.grid(1), 120); c.put32(t.grid(1) + 8, 769);
                        require_rejected(verify, "frame left at classic coordinates"); restore();
                    }
                    {   // a measured text area stays behind
                        bool done = false;
                        for (unsigned k = 0; k < t.controls() && !done; ++k)
                            if (c.i32(t.control(k) + 0x28) && c.i32(t.control(k) + 0x2c)) { c.put32(t.control(k) + 0x28, c.i32(t.control(k) + 0x28) - 40); done = true; }
                        require(done, "Saved game Info fixture found no measured text area to mutate");
                        require_rejected(verify, "text area left behind"); restore();
                    }
                    verify();
                    on = false; select_new_screens(false); build(canvas);
                }
                // Ok (the single button) dismisses the screen: same result, records and RNG with and without the layout.
                std::vector<std::uint8_t> outcome;
                const int ok = t.find(1);
                require(ok >= 0 && t.hit(ok) == ok, "Saved game Info Ok button missing");
                const auto rng = random_state(t.s);
                const auto result = std::int32_t(t.invoke(c.u32(c.u32(t.history() + 8)), {unsigned(ok)}));
                require(random_state(t.s) == rng, "Saved game Info Ok changed the RNG");
                const auto after = records();
                for (unsigned shift : {24u, 16u, 8u, 0u}) outcome.push_back(std::uint32_t(result) >> shift);
                outcome.insert(outcome.end(), after.begin(), after.end());
                if (!adaptive) baseline = outcome;
                else require(outcome == baseline, "Adaptive saved game Info changed the original command outcome");
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string("Saved game Info ") + (career ? "with" : "without") + " a career" + (adaptive ? " adaptive: " : " original: ") + e.what());
            }
        }
        std::cout << "saved game Info " << (career ? "with" : "without") << " a career: dialog moved whole over a canvas-wide backdrop, original input, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

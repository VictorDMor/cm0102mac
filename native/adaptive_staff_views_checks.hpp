// The pages of a non-playing person's profile other than the attributes table (builder 0x10389ce0, opened
// through its original opener 0x10389660 on a disposable copy of an existing capture, with the arguments the
// profile's callers pass): Injuries & Bans (a message), Contract and Transfer (two-column tables or a message),
// History (the career as a three-column table, the manager statistics as a two-column one) and the Info page of
// the club chairman, which has no attributes. Built with New Screens off and on at six canvases; the adaptive run
// keeps every control, command, record and RNG draw and only moves them: the frame of the attributes page (a
// panel at most 1500 wide with the title, tabs, birth line, table, job title and compact Back/Next), the table with
// its original rows at most 32px tall and the job title right under it. Mutants of each promise must be refused by
// the same checker. Needs TransferScene (adaptive_transfer_status_checks.hpp) and require_rejected.
struct StaffPage {
    const char* name; unsigned section, view;
    std::function<bool(unsigned)> chooses;
};

// The table of the classic page (the grid at 110..780 that ends at 510), or -1 for a page without one.
inline int staff_page_table(TransferScene& t, const std::vector<std::uint8_t>& old) {
    int body = -1;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const unsigned at = 4 + i * 0xbf0;
        const ScreenRect before{display_word(old, at), display_word(old, at + 4), display_word(old, at + 8), display_word(old, at + 12)};
        if (before.left == 110 && before.right == 780 && before.bottom == 510 && before.height() >= 100) {
            require(body < 0, "A staff page with two tables");
            body = int(i);
        }
    }
    return body;
}

// What the layout promises for a non-playing page, read from the guest after it ran. `old` is the display image
// from before it.
inline void verify_staff_page(TransferScene& t, GuiCanvas size, const std::vector<std::uint8_t>& old, const char* what) {
    auto& c = t.c;
    const std::string name = what;
    const ScreenLayout shell{size};
    const auto content = shell.content(160);
    const int width = std::min(1500, content.width());
    ScreenRect panel{content.left + (content.width() - width) / 2, 0, 0, 0};
    panel.right = panel.left + width;
    const auto old_rect = [&](unsigned at) {
        return ScreenRect{display_word(old, at), display_word(old, at + 4), display_word(old, at + 8), display_word(old, at + 12)};
    };
    constexpr ScreenRect title{100,10,790,70}, byline{100,25,790,55}, tabs{100,80,790,115}, bio{110,125,780,155},
                         menu{110,125,360,145}, classic_footer{100,555,790,590};
    const int body = staff_page_table(t, old);
    int changed = 0;
    for (unsigned i = 0; i < t.grids(); ++i) if (!(old_rect(4 + i * 0xbf0) == t.rect(t.grid(i)))) ++changed;
    require(changed > 0, (name + ": layout did not run, the page stays at classic coordinates").c_str());
    const auto body_before = body >= 0 ? old_rect(4 + unsigned(body) * 0xbf0) : ScreenRect{110,160,780,510};
    const int rows = body >= 0 ? c.u8(t.grid(body) + 0xbb1) : 16;
    const int line = std::min(32, (content.bottom - 35 - body_before.top - 5) / rows);
    const ScreenRect expected_body{panel.left, body_before.top, panel.right, body_before.top + rows * line};
    if (body >= 0)
        require(t.rect(t.grid(body)) == expected_body, (name + ": table not in the panel at its rows' height (<= 32px)").c_str());
    const int role_top = expected_body.bottom + 5;
    require(role_top + 30 + 10 + 35 <= size.height, (name + ": job title or footer below the canvas").c_str());
    bool job = false, action = false, footer = false;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto before = old_rect(4 + i * 0xbf0), after = t.rect(t.grid(i));
        if (int(i) == body) continue;
        if (before == title || before == byline || before == tabs || before == bio)
            require(after == ScreenRect{panel.left, before.top, panel.right, before.bottom}, (name + ": frame row not in the panel").c_str());
        else if (before == menu)
            require(after == ScreenRect{panel.left, before.top, panel.left + before.width(), before.bottom}, (name + ": menu not at the panel's left").c_str());
        else if (before == classic_footer || before == shell.footer()) {
            footer = true;
            require(after == ScreenRect{panel.right - 2 * ui::button_width(0), role_top + 40, panel.right, role_top + 75}, (name + ": footer not compact under the job title").c_str());
        } else
            require(before == after, (name + ": a popup or sidebar grid moved").c_str());
    }
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i);
        const unsigned old_at = 0xba864 + i * 0x17c;
        const int owner = c.i16(at + 0x72);
        if (owner < 0) {
            const auto before = old_rect(old_at + 0x10), after = t.rect(at + 0x10);
            if (before == ScreenRect{660,4,785,24}) {
                action = true;
                require(after == ScreenRect{panel.right - 130, 4, panel.right - 5, 24}, (name + ": Action menu not at the panel's right").c_str());
            } else if (before == ScreenRect{110,515,780,545}) {
                job = true;
                require(after == ScreenRect{panel.left, role_top, panel.right, role_top + 30}, (name + ": job title not under the table").c_str());
            } else if (before == ScreenRect{110,150,780,180})
                require(after == ScreenRect{panel.left, 150, panel.right, 180}, (name + ": section heading not in the panel").c_str());
            continue;
        }
        // A text with its own bounds keeps its place in the middle of its grid.
        const auto x0 = display_word(old, old_at + 0x28), x1 = display_word(old, old_at + 0x2c);
        if (x0 > 0) {
            const auto grid_before = old_rect(4 + unsigned(owner) * 0xbf0), grid_after = t.rect(t.grid(owner));
            const int before_offset = x0 + x1 - grid_before.left - grid_before.right;
            const int after_offset = c.i32(at + 0x28) + c.i32(at + 0x2c) - grid_after.left - grid_after.right;
            require(std::abs(after_offset - before_offset) <= 2, (name + ": centred text left its grid's middle").c_str());
            require(c.i32(at + 0x2c) - c.i32(at + 0x28) == x1 - x0, (name + ": text bounds changed width").c_str());
        }
        // Published cells of the table stay inside it.
        if (owner == body) {
            const auto cell = t.rect(at + 0x10), table = t.rect(t.grid(body));
            require(cell.right == 0 || (cell.left >= table.left && cell.right <= table.right && cell.top >= table.top - 1 &&
                    cell.bottom <= table.bottom + 1), (name + ": a cell left the table").c_str());
        }
    }
    require(job && action && footer, (name + ": the job title, Action menu or footer is missing").c_str());
}

void staff_pages_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(true);
    std::filesystem::create_directories(temp.path / "user" / "Files");
    TransferScene t(path, temp.path);
    auto& c = t.c;
    const auto table = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    const auto person_at = [&](unsigned i) { return table + i * 0x70; };
    const auto club_staff = [&](unsigned p) { return c.u8(p + 0x62) >= 3 && c.u8(p + 0x62) <= 10 && !c.u8(p + 0x60) && c.u32(p + 0x24); };
    const auto free_manager = [&](unsigned p) { return !c.u8(p + 0x62) && c.u8(p + 0x60) == 5 && !c.u32(p + 0x24); };
    const auto chairman = [&](unsigned p) { return c.u8(p + 0x62) == 1 && c.u32(p + 0x24); };
    const std::vector<StaffPage> pages{
        {"contract of club staff", 3, 0, club_staff},
        {"transfer page of club staff", 4, 0, club_staff},
        {"injuries of club staff", 2, 0, club_staff},
        {"career of a manager", 5, 1, free_manager},
        {"manager statistics", 5, 16, free_manager},
        {"contract message of a manager without a club", 3, 0, free_manager},
        {"chairman's profile", 1, 0, chairman},
        {"chairman's contract", 3, 0, chairman},
        {"chairman's history", 5, 1, chairman},
    };
    for (const auto& page : pages) {
        unsigned person = 0, attributes = 0;
        const auto open = [&] {
            t.invoke(0x10389660, {person, page.section, 1, 0, 1});
            require(t.builder() == 0x10389ce0 && t.value(0) == person && t.value(1) == page.section && t.value(4) == 1,
                    "The profile opener did not open the requested non-playing page");
            if (page.view) t.set_value(5, page.view);
        };
        // The first person of the kind whose original page builds here: a career or statistics page reads its
        // records from the game's files, which the disposable platform lacks, and a person that has any
        // records runs the original's file loop until the budget ends.
        for (unsigned i = 0; i < count - 16 && !person; ++i) {
            const auto candidate = person_at(i);
            if (c.u32(candidate + 0x14) || !c.u32(candidate + 0x1c) || !page.chooses(candidate)) continue;
            const auto registers = t.s.registers; const auto unique = t.s.unique; const auto pc = t.s.pc;
            person = candidate; attributes = c.u32(candidate + 0x1c);
            try {
                select_new_screens(false);
                open();
                t.s.memory.clear(c.sp() - 0x10000, 0x10000);
                for (const unsigned entry : {0x10719560u, 0x10389ce0u}) {
                    c.set({{3, t.display}, {4, 1}, {5, 0}});
                    t.s.budget = t.s.executed + 50000000; c.call(entry, return_sentinel);
                }
            } catch (const std::exception&) {
                t.s.registers = registers; t.s.unique = unique; t.s.pc = pc; person = 0;
            }
        }
        require(person, (std::string("Staff page fixture lacks a person whose original page builds for ") + page.name).c_str());
        const auto records = [&] {
            std::vector<std::uint8_t> bytes;
            for (const auto& [at, size] : {std::pair{person, 0x70u}, {attributes, 0x40u}, {t.history(), 0x1fcu}}) {
                const auto part = t.s.memory.copy_out(at, size); bytes.insert(bytes.end(), part.begin(), part.end());
            }
            const auto rng = random_state(t.s); bytes.insert(bytes.end(), rng.begin(), rng.end());
            return bytes;
        };
        // The outcome of the original handler for the first other tab and for Back, from a fresh page.
        const auto outcome = [&](bool tab) {
            open();
            t.s.memory.clear(c.sp() - 0x10000, 0x10000);
            t.rebuild({801, 601});
            int pick = -1;
            for (unsigned i = 0; i < t.controls() && pick < 0; ++i)
                if (tab ? (t.c.u32(t.control(i) + 8) == 17 && t.enabled(i)) : t.c.u32(t.control(i) + 8) == 0xfffffffeu) pick = int(i);
            require(pick >= 0 && t.hit(pick) == pick, "Staff page: the tab or Back button is not under its own middle");
            std::vector<std::uint8_t> bytes;
            const auto result = std::int32_t(t.invoke(t.c.u32(t.c.u32(t.history() + 8)), {unsigned(pick)}));
            for (unsigned shift : {24u, 16u, 8u, 0u}) bytes.push_back(std::uint32_t(result) >> shift);
            const auto after = t.s.memory.copy_out(person, 0x70); bytes.insert(bytes.end(), after.begin(), after.end());
            bytes.push_back(t.builder() == 0x10389ce0 ? t.value(1) : 0xff);
            return bytes;
        };
        std::vector<std::uint8_t> baseline_tab, baseline_back;
        for (const bool adaptive : {false, true}) {
            select_new_screens(adaptive);
            try {
                // The gate follows the preference and refuses the states the layout was not written for.
                open();
                t.check_gate(adaptive, "Staff page gate disagrees with preference");
                if (adaptive) {
                    const unsigned status = c.u8(person + 0x62), view = page.view ? t.value(5) : 0;
                    c.put8(person + 0x62, 2);
                    require(!adaptive_screen_available(t.s, 0x10389ce0), "Status 2 staff passed the gate");
                    c.put8(person + 0x62, status);
                    t.set_value(4, 0);
                    require(!adaptive_screen_available(t.s, 0x10389ce0), "A staff page without its staff view passed the gate");
                    t.set_value(4, 1);
                    c.put32(person + 0x1c, 0);
                    require(!adaptive_screen_available(t.s, 0x10389ce0), "A person without attributes passed the gate");
                    c.put32(person + 0x1c, attributes);
                    if (page.section == 5) {
                        t.set_value(5, 2);
                        require(!adaptive_screen_available(t.s, 0x10389ce0), "A player's career view passed the staff gate");
                        t.set_value(5, view);
                    }
                    require(adaptive_screen_available(t.s, 0x10389ce0), "Restored staff page no longer passes its gate");
                }
                std::vector<std::uint8_t> old;
                const auto build = [&](GuiCanvas size) {
                    t.s.memory.clear(c.sp() - 0x10000, 0x10000);
                    try { t.rebuild(size); } catch (const std::exception&) {
                        std::fprintf(stderr, "pc %x lr %x\n", t.s.pc, c.lr());
                        for (auto frame = c.sp(), n = 0u; frame && n < 12; ++n) { const auto next = c.u32(frame); std::fprintf(stderr, " frame %x saved lr %x\n", frame, c.u32(next + 8)); frame = next; }
                        throw;
                    }
                    old = t.layout(records, "Staff page");
                    if (!adaptive || size.original()) {
                        require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Classic staff page changed");
                        return;
                    }
                    verify_staff_page(t, size, old, page.name);
                    // The original in-place refresh keeps the layout's bounds.
                    std::vector<std::uint8_t> boxes, again;
                    const auto sample = [&](std::vector<std::uint8_t>& out) {
                        out.clear();
                        for (unsigned k = 0; k < t.controls(); ++k) {
                            const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end());
                        }
                    };
                    sample(boxes);
                    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
                    sample(again);
                    require(again == boxes, "Staff page redraw lost the layout's control bounds");
                };
                if (!adaptive) build({800, 600});
                else {
                    for (const auto size : transfer_canvases()) build(size);
                    const GuiCanvas canvas{1280, 900};
                    build(canvas);
                    // Mutants: each geometric promise, broken in the guest, must be refused by the checker.
                    const auto verify = [&] { verify_staff_page(t, canvas, old, page.name); };
                    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
                    verify();
                    const auto standalone = [&](ScreenRect original) {
                        for (unsigned k = 0; k < t.controls(); ++k) {
                            const unsigned at = 0xba864 + k * 0x17c + 0x10;
                            if (c.i16(t.control(k) + 0x72) < 0 && ScreenRect{display_word(old, at), display_word(old, at + 4),
                                    display_word(old, at + 8), display_word(old, at + 12)} == original) return t.control(k);
                        }
                        throw std::runtime_error("Staff page fixture lacks a standalone control to mutate");
                    };
                    const auto put_rect = [&](unsigned at, ScreenRect r) {
                        c.put32(at, r.left); c.put32(at + 4, r.top); c.put32(at + 8, r.right); c.put32(at + 12, r.bottom);
                    };
                    put_rect(standalone({660,4,785,24}) + 0x10, {660,4,785,24});
                    require_rejected(verify, "Action menu left at classic coordinates"); restore();
                    put_rect(standalone({110,515,780,545}) + 0x10, {110,515,780,545});
                    require_rejected(verify, "job title left at its classic row"); restore();
                    {   // the footer stays at the bottom row
                        bool done = false;
                        for (unsigned k = 0; k < t.grids() && !done; ++k)
                            if (c.u8(t.grid(k) + 0xbb0) == 2 && c.u8(t.grid(k) + 0xbb1) == 1 && t.rect(t.grid(k)).left > 100 && t.rect(t.grid(k)).top > 600) {
                                put_rect(t.grid(k), {100, canvas.height - 45, 1270, canvas.height - 10}); done = true;
                            }
                        require(done, "Staff page fixture found no footer to mutate");
                        require_rejected(verify, "footer left at the bottom row"); restore();
                    }
                    put_rect(t.grid(0), {100, 10, 790, 70});
                    require_rejected(verify, "title left at its classic width"); restore();
                    if (const auto body = staff_page_table(t, old); body >= 0) {
                        const auto box = t.rect(t.grid(body));
                        c.put32(t.grid(body) + 12, box.bottom + 40);
                        require_rejected(verify, "table taller than its rows allow"); restore();
                        c.put32(t.grid(body) + 8, 780);
                        require_rejected(verify, "table left at its classic width"); restore();
                    }
                    {   // a centred text stays at its classic bounds
                        bool done = false;
                        for (unsigned k = 0; k < t.controls() && !done; ++k) {
                            const unsigned old_at = 0xba864 + k * 0x17c;
                            if (c.i16(t.control(k) + 0x72) < 0 || display_word(old, old_at + 0x28) <= 0) continue;
                            c.put32(t.control(k) + 0x28, display_word(old, old_at + 0x28));
                            c.put32(t.control(k) + 0x2c, display_word(old, old_at + 0x2c)); done = true;
                        }
                        require(done, "Staff page fixture found no centred text to mutate");
                        require_rejected(verify, "centred text left at classic bounds"); restore();
                    }
                    verify();
                }
                // The original handler answers the first other tab and Back alike with and without the layout.
                const auto tab = outcome(true), back = outcome(false);
                if (!adaptive) { baseline_tab = tab; baseline_back = back; }
                else require(tab == baseline_tab && back == baseline_back, "Adaptive staff page changed an original command outcome");
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string("Staff page ") + page.name + (adaptive ? " adaptive: " : " original: ") + e.what());
            }
        }
        std::cout << "staff page " << page.name << ": frame geometry, original input, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

// The Info page of a player who is also staff (a player-manager or player-coach) in its staff view (builder 0x10389ce0,
// view 1, opened through 0x10389660 as the profile's callers do): the coach's ratings and preferences, as on the staff
// profile, with the player's seven-row season summary 5 under them and the job title under the summary. Built with New
// Screens off and on at six canvases: the tables share the panel (at most 1500 wide) in their classic order, rows at
// most 32px, the summary 5-10 under the taller of the two, the job title 5 under it and Back/Next 10 under that; the
// Staff/Player menu's arrow stays 5 inside the panel, on the player view too (the title's history arrow stays at 105).
inline void verify_player_staff_info(TransferScene& t, GuiCanvas size, const std::vector<std::uint8_t>& old, bool staff_view) {
    auto& c = t.c;
    const ScreenLayout shell{size};
    const auto content = shell.content(160);
    const int width = std::min(1500, content.width());
    ScreenRect panel{content.left + (content.width() - width) / 2, 0, 0, 0};
    panel.right = panel.left + width;
    const auto old_rect = [&](unsigned at) {
        return ScreenRect{display_word(old, at), display_word(old, at + 4), display_word(old, at + 8), display_word(old, at + 12)};
    };
    constexpr ScreenRect title{100,10,790,70}, byline{100,25,790,55}, tabs{100,80,790,115}, bio{110,125,780,155},
                         classic_footer{100,555,790,590}, job_line{110,515,780,545};
    unsigned arrows = 0;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto before = old_rect(0xba864 + i * 0x17c + 0x10);
        if (c.i16(t.control(i) + 0x72) >= 0 || (before != ScreenRect{105,15,120,35} && before != ScreenRect{115,130,130,150})) continue;
        ++arrows;
        // The title's history arrow stays with the full-width title; the Staff/Player arrow follows the birth line.
        const int left = before.left == 105 ? 105 : panel.left + 5;
        require(t.rect(t.control(i) + 0x10) == ScreenRect{left, before.top, left + 15, before.bottom},
                "Player/staff profile: the title arrow left the title or the Staff/Player arrow is not 5 inside the panel");
        // The picker under the arrow's middle: the Staff/Player arrow opens its menu (the picker records and places the
        // popup instead of returning the control). The display is put back after.
        const auto image = t.s.memory.copy_out(t.display, 0x129da8);
        const int popup = c.i16(t.control(i) + 0x74), hit = t.hit(i);
        const bool opened = popup >= 0 && hit == -1 && c.u8(t.display) == 1 && c.i16(t.display + 0x12a930) == popup;
        t.s.memory.copy_in(t.display, image);
        require(hit == int(i) || opened, "Player/staff profile: an arrow is not under its own middle");
    }
    require(arrows == 2, "Player/staff profile: the title arrow or the Staff/Player menu is missing");
    if (!staff_view) return;
    int ratings = -1, prefs = -1, summary = -1, backing = -1;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto before = old_rect(4 + i * 0xbf0);
        const unsigned columns = c.u8(t.grid(i) + 0xbb0), rows = c.u8(t.grid(i) + 0xbb1);
        if (before.left != 110 || before.right != 780) continue;
        if (before.top == 160 && columns == 4) ratings = int(i);
        else if (columns == 2 && before.top > 160 && before.bottom < 510) prefs = int(i);
        else if (columns == 12 && rows == 7) summary = int(i);
        else if (columns == 1 && before.bottom == 510) backing = int(i);
    }
    require(ratings >= 0 && prefs >= 0 && summary >= 0 && backing >= 0, "Player/staff profile: a table is missing");
    const auto r = t.rect(t.grid(ratings)), p = t.rect(t.grid(prefs)), m = t.rect(t.grid(summary));
    require(old_rect(4 + summary * 0xbf0).top == old_rect(4 + prefs * 0xbf0).bottom + 5, "Player/staff profile: classic summary not 5 under the preferences");
    require(r.top == 160 && r.left == panel.left && r.right <= panel.right && p.right == panel.right && p.left >= panel.left &&
            p.top >= r.top, "Player/staff profile: ratings or preferences not in the panel");
    const int pitch = m.height() / 7;
    require(m.left == panel.left && m.right == panel.right && pitch >= 1 && pitch <= 32 && m.height() == 7 * pitch,
            "Player/staff profile: summary not across the panel at its seven rows (<= 32px)");
    const int above = std::max(r.bottom, p.bottom);
    require(m.top >= above + 5 && m.top <= above + 10, "Player/staff profile: summary not 5-10 under the ratings and preferences");
    require(t.rect(t.grid(backing)) == m, "Player/staff profile: the summary's background left it");
    const int role_top = m.bottom + 5;
    bool job = false, action = false, footer = false;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i);
        const unsigned old_at = 0xba864 + i * 0x17c;
        const int owner = c.i16(at + 0x72);
        if (owner < 0) {
            const auto before = old_rect(old_at + 0x10), after = t.rect(at + 0x10);
            if (before == job_line) {
                job = true;
                require(after == ScreenRect{panel.left, role_top, panel.right, role_top + 30}, "Player/staff profile: job title not 5 under the summary");
            } else if (before == ScreenRect{660,4,785,24}) {
                action = true;
                require(after == ScreenRect{panel.right - 130, 4, panel.right - 5, 24}, "Player/staff profile: Action menu not at the panel's right");
            }
            continue;
        }
        const auto x0 = display_word(old, old_at + 0x28), x1 = display_word(old, old_at + 0x2c);
        if (owner == summary && x0 > 0) {
            const int moved = c.i32(at + 0x28) + c.i32(at + 0x2c) - m.left - m.right, was = x0 + x1 - 110 - 780;
            require(std::abs(moved - was) <= 2, "Player/staff profile: a summary text left its place in the table");
        }
    }
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto before = old_rect(4 + i * 0xbf0), after = t.rect(t.grid(i));
        if (int(i) == ratings || int(i) == prefs || int(i) == summary || int(i) == backing) continue;
        if (before == title || before == byline || before == tabs || before == bio)
            require(after == ScreenRect{panel.left, before.top, panel.right, before.bottom}, "Player/staff profile: frame row not in the panel");
        else if (before == classic_footer || before == shell.footer()) {
            footer = true;
            require(after.right == panel.right && after.top == role_top + 40 && after.bottom == role_top + 75 && after.bottom <= size.height,
                    "Player/staff profile: Back/Next not 10 under the job title");
        } else if (after != before)
            throw std::runtime_error("Player/staff profile: grid " + std::to_string(i) + " moved from " + std::to_string(before.left) + "," +
                std::to_string(before.top) + "," + std::to_string(before.right) + "," + std::to_string(before.bottom) + " to " +
                std::to_string(after.left) + "," + std::to_string(after.top) + "," + std::to_string(after.right) + "," +
                std::to_string(after.bottom) + " on " + std::to_string(size.width) + "x" + std::to_string(size.height));
    }
    require(job && action && footer, "Player/staff profile: the job title, Action menu or footer is missing");
}

void player_staff_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(true);
    std::filesystem::create_directories(temp.path / "user" / "Files");
    TransferScene t(path, temp.path);
    auto& c = t.c;
    const auto table = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    unsigned person = 0;
    const auto open = [&](unsigned view) {
        t.invoke(0x10389660, {person, 1, 1, 0, view});
        require(t.builder() == 0x10389ce0 && t.value(0) == person && t.value(1) == 1 && t.value(4) == view,
                "The profile opener did not open the player's Info page in the requested view");
    };
    for (unsigned i = 0; i < count - 16 && !person; ++i) {
        const auto candidate = table + i * 0x70;
        if (c.u32(candidate + 0x14) && c.u32(candidate + 0x1c) && c.u8(candidate + 0x62) != 2) person = candidate;
    }
    require(person, "Fixture lacks a player who is also staff");
    const auto attributes = c.u32(person + 0x1c), player = c.u32(person + 0x14);
    const auto records = [&] {
        std::vector<std::uint8_t> bytes;
        for (const auto& [at, size] : {std::pair{person, 0x70u}, {attributes, 0x40u}, {player, 0x60u}, {t.history(), 0x1fcu}}) {
            const auto part = t.s.memory.copy_out(at, size); bytes.insert(bytes.end(), part.begin(), part.end());
        }
        const auto rng = random_state(t.s); bytes.insert(bytes.end(), rng.begin(), rng.end());
        return bytes;
    };
    // The gate: the staff view needs the staff attributes; view 2 stays classic; the player view is the player page.
    open(1);
    t.check_gate(true, "Player/staff Info gate disagrees with preference");
    c.put32(person + 0x1c, 0);
    require(!adaptive_screen_available(t.s, 0x10389ce0), "A player without staff attributes passed the staff view's gate");
    c.put32(person + 0x1c, attributes);
    t.set_value(4, 2);
    require(!adaptive_screen_available(t.s, 0x10389ce0), "Info's view 2 passed the gate");
    t.set_value(4, 1);
    select_new_screens(false);
    require(!adaptive_screen_available(t.s, 0x10389ce0), "Disabled preference still adapts the player/staff Info");
    for (const unsigned view : {1u, 0u}) {
        open(view);
        std::vector<std::uint8_t> old;
        const auto build = [&](GuiCanvas size, bool adaptive) {
            select_new_screens(adaptive);
            t.s.memory.clear(c.sp() - 0x10000, 0x10000);
            t.rebuild(size);
            ui::clear_last_decline();
            old = t.layout(records, "Player/staff profile");
            if (!adaptive || size.original()) {
                require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Classic player/staff profile changed");
                return;
            }
            const auto decline = ui::last_decline();
            require(decline.screen.empty(), (std::string("Player/staff profile declined: ") + std::string(decline.slot) + " " +
                                             std::string(decline.reason)).c_str());
            verify_player_staff_info(t, size, old, view == 1);
        };
        build({800, 600}, false);
        if (view == 0) { build({3200, 1800}, true); continue; }
        for (const auto size : transfer_canvases()) build(size, true);
        // Mutants at a canvas where the panel is centred: each promise, broken in the guest, must be refused.
        const GuiCanvas canvas{3200, 1800};
        build(canvas, true);
        const auto verify = [&] { verify_player_staff_info(t, canvas, old, true); };
        const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
        const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
        const auto put_rect = [&](unsigned at, ScreenRect r) {
            c.put32(at, r.left); c.put32(at + 4, r.top); c.put32(at + 8, r.right); c.put32(at + 12, r.bottom);
        };
        const auto grid_was = [&](unsigned columns, unsigned rows) {
            for (unsigned k = 0; k < t.grids(); ++k)
                if (c.u8(t.grid(k) + 0xbb0) == columns && c.u8(t.grid(k) + 0xbb1) == rows && display_word(old, 4 + k * 0xbf0) == 110)
                    return t.grid(k);
            throw std::runtime_error("Player/staff profile fixture lacks a grid to mutate");
        };
        const auto standalone = [&](ScreenRect original) {
            for (unsigned k = 0; k < t.controls(); ++k) {
                const unsigned at = 0xba864 + k * 0x17c + 0x10;
                if (c.i16(t.control(k) + 0x72) < 0 && ScreenRect{display_word(old, at), display_word(old, at + 4),
                        display_word(old, at + 8), display_word(old, at + 12)} == original) return t.control(k);
            }
            throw std::runtime_error("Player/staff profile fixture lacks a standalone control to mutate");
        };
        verify();
        const auto summary = grid_was(12, 7);
        put_rect(summary, ScreenRect{display_word(old, summary - t.display), display_word(old, summary - t.display + 4),
                                     display_word(old, summary - t.display + 8), display_word(old, summary - t.display + 12)});
        require_rejected(verify, "summary left at classic coordinates"); restore();
        {   // the summary and its background moved up over the preferences
            const auto box = t.rect(summary);
            for (unsigned k = 0; k < t.grids(); ++k)
                if (t.rect(t.grid(k)) == box) put_rect(t.grid(k), {box.left, box.top - 10, box.right, box.bottom - 10});
            require_rejected(verify, "summary over the preferences"); restore();
        }
        put_rect(standalone({110,515,780,545}) + 0x10, {110,515,780,545});
        require_rejected(verify, "job title left at its classic row"); restore();
        put_rect(standalone({115,130,130,150}) + 0x10, {115,130,130,150});
        require_rejected(verify, "Staff/Player menu left at its classic place"); restore();
        verify();
    }
    std::cout << "player/staff Info: staff view frame and summary, arrows, records/RNG and guest ABI preserved" << std::endl;
    initialize_new_screens();
}

// Compare Players (builder 0x1038e350, opened through its original opener 0x10389bf0 with the two players of the
// manager's comparison list), built with New Screens off and on at six canvases for an outfield pair and for a
// goalkeeper against an outfield player: the stack of tables (attributes, positions, legend, better/equal line)
// keeps its order, rows and gaps in a panel at most 1500 wide, every row at most 32px, the positions line right
// under it and the compact Back/Next; the season heading that spans the last two attribute columns follows them.
inline void verify_compare_page(TransferScene& t, GuiCanvas size, const std::vector<std::uint8_t>& old, const char* what) {
    auto& c = t.c;
    const std::string name = what;
    const ScreenLayout shell{size};
    const auto content = shell.content(115);
    const int width = std::min(1500, content.width());
    ScreenRect panel{content.left + (content.width() - width) / 2, 0, 0, 0};
    panel.right = panel.left + width;
    const auto old_rect = [&](unsigned at) {
        return ScreenRect{display_word(old, at), display_word(old, at + 4), display_word(old, at + 8), display_word(old, at + 12)};
    };
    constexpr ScreenRect title{100,10,790,70}, byline{100,25,790,55}, bio{110,80,780,110}, classic_footer{100,555,790,590}, job_line{110,515,780,545};
    // The classic stack: bands of grids that share a rectangle, in order, with their rows.
    struct Band { int top, bottom, rows; };
    std::vector<Band> bands;
    int changed = 0;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto before = old_rect(4 + i * 0xbf0);
        if (!(before == t.rect(t.grid(i)))) ++changed;
        if (before.left != 110 || before.right != 780 || before == bio || before.top < 115 || before.bottom > 510) continue;
        const int rows = c.u8(t.grid(i) + 0xbb1);
        const auto same = std::find_if(bands.begin(), bands.end(), [&](const Band& b) { return b.top == before.top && b.bottom == before.bottom; });
        if (same == bands.end()) bands.push_back({before.top, before.bottom, rows}); else same->rows = std::max(same->rows, rows);
    }
    require(changed > 0, (name + ": layout did not run, the page stays at classic coordinates").c_str());
    std::sort(bands.begin(), bands.end(), [](const Band& a, const Band& b) { return a.top < b.top; });
    require(bands.size() >= 3, (name + ": the table stack is missing").c_str());
    int total = 0, gaps = 0;
    for (std::size_t i = 0; i < bands.size(); ++i) {
        total += bands[i].rows;
        if (i + 1 < bands.size()) gaps += bands[i + 1].top - bands[i].bottom;
    }
    const int job_gap = job_line.top - bands.back().bottom;
    const int line = std::min(32, (content.bottom - 30 - job_gap - gaps - bands.front().top) / total);
    int top = bands.front().top;
    std::vector<ScreenRect> placed;
    for (std::size_t i = 0; i < bands.size(); ++i) {
        placed.push_back({panel.left, top, panel.right, top + bands[i].rows * line});
        top = placed.back().bottom + (i + 1 < bands.size() ? bands[i + 1].top - bands[i].bottom : 0);
    }
    const int role_top = placed.back().bottom + job_gap;
    require(role_top + 30 + 10 + 35 <= size.height, (name + ": positions line or footer below the canvas").c_str());
    bool job = false, footer = false;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto before = old_rect(4 + i * 0xbf0), after = t.rect(t.grid(i));
        const auto band = std::find_if(bands.begin(), bands.end(), [&](const Band& b) { return b.top == before.top && b.bottom == before.bottom; });
        if (before.left == 110 && before.right == 780 && band != bands.end() && !(before == bio))
            require(after == placed[std::size_t(band - bands.begin())], (name + ": table not stacked in the panel at its rows' height (<= 32px)").c_str());
        else if (before == title || before == byline || before == bio)
            require(after == ScreenRect{panel.left, before.top, panel.right, before.bottom}, (name + ": heading row not in the panel").c_str());
        else if (before == classic_footer || before == shell.footer()) {
            footer = true;
            require(after == ScreenRect{panel.right - 2 * ui::button_width(0), role_top + 40, panel.right, role_top + 75}, (name + ": footer not compact under the positions line").c_str());
        } else
            require(before == after, (name + ": a popup or sidebar grid moved").c_str());
    }
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i);
        const unsigned old_at = 0xba864 + i * 0x17c;
        const int owner = c.i16(at + 0x72);
        if (owner < 0) {
            if (old_rect(old_at + 0x10) == job_line) {
                job = true;
                require(t.rect(at + 0x10) == ScreenRect{panel.left, role_top, panel.right, role_top + 30}, (name + ": positions line not under the tables").c_str());
            }
            continue;
        }
        const auto x0 = display_word(old, old_at + 0x28), x1 = display_word(old, old_at + 0x2c);
        const auto grid_before = old_rect(4 + unsigned(owner) * 0xbf0), grid_after = t.rect(t.grid(owner));
        if (x0 > 0) {
            const bool season = c.u8(t.grid(owner) + 0xbb0) == 6 && x0 == grid_before.left + display_word(old, 4 + unsigned(owner) * 0xbf0 + 0x1c + 16) &&
                                x1 == grid_before.left + display_word(old, 4 + unsigned(owner) * 0xbf0 + 0x10c + 20);
            if (season) {
                require(c.i32(at + 0x28) == grid_after.left + c.i32(t.grid(owner) + 0x1c + 16) && c.i32(at + 0x2c) == grid_after.left + c.i32(t.grid(owner) + 0x10c + 20),
                        (name + ": the season heading does not span the last two columns").c_str());
            } else {
                const int before_offset = x0 + x1 - grid_before.left - grid_before.right;
                const int after_offset = c.i32(at + 0x28) + c.i32(at + 0x2c) - grid_after.left - grid_after.right;
                require(std::abs(after_offset - before_offset) <= 2 && c.i32(at + 0x2c) - c.i32(at + 0x28) == x1 - x0, (name + ": centred text left its grid's middle").c_str());
            }
        }
        if (grid_before.left == 110 && grid_before.right == 780 && grid_before.top >= 115) {
            const auto cell = t.rect(at + 0x10);
            require(cell.right == 0 || (cell.left >= grid_after.left && cell.right <= grid_after.right && cell.top >= grid_after.top - 1 && cell.bottom <= grid_after.bottom + 1),
                    (name + ": a cell left its table").c_str());
        }
    }
    require(job && footer, (name + ": the positions line or the footer is missing").c_str());
}

void compare_players_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    select_new_screens(true);
    std::filesystem::create_directories(temp.path / "user" / "Files");
    TransferScene t(path, temp.path);
    auto& c = t.c;
    const auto count = c.u32(c.toc(-0x7be4));
    const auto human = c.u32(t.manager + 4);
    const auto slot = unsigned(std::uint8_t(c.u32(human) - count + 16));
    const auto list = c.u32(c.toc(-0x7b1c));
    require(slot <= 15 && list, "Compare Players fixture lacks the comparison list");
    std::vector<unsigned> outfield, keepers;
    for (unsigned j = 0; j < 50; ++j) {
        const auto person = c.u32(t.managed + 0x98 + j * 4);
        if (!person || c.u8(person + 0x62) != 11 || !c.u32(person + 0x14)) continue;
        (c.u8(c.u32(person + 0x14) + 0xf) == 20 ? keepers : outfield).push_back(person);
    }
    require(outfield.size() >= 2 && !keepers.empty(), "Compare Players fixture needs two outfield players and a goalkeeper");
    const std::vector<std::pair<const char*, std::pair<unsigned, unsigned>>> pairs{
        {"two outfield players", {outfield[0], outfield[1]}}, {"goalkeeper and outfield player", {keepers[0], outfield[0]}}};
    const unsigned first_at = list + 0x68 + slot * 4, second_at = list + 0xa8 + slot * 4;
    for (const auto& [name, players] : pairs) {
        const auto [first, second] = players;
        const auto open = [&] {
            c.put32(first_at, first); c.put32(second_at, second);
            t.invoke(0x10389bf0, {first});
            require(t.builder() == 0x1038e350, "The Compare Players opener did not open the comparison");
        };
        const auto records = [&] {
            std::vector<std::uint8_t> bytes;
            for (const auto at : {first, second, c.u32(first + 0x14), c.u32(second + 0x14), t.history()}) {
                const auto part = t.s.memory.copy_out(at, 0x70); bytes.insert(bytes.end(), part.begin(), part.end());
            }
            const auto rng = random_state(t.s); bytes.insert(bytes.end(), rng.begin(), rng.end());
            return bytes;
        };
        // The outcome of the original handler for Back from a fresh page.
        const auto outcome = [&] {
            open();
            t.s.memory.clear(c.sp() - 0x10000, 0x10000);
            t.rebuild({801, 601});
            int pick = -1;
            for (unsigned i = 0; i < t.controls() && pick < 0; ++i) if (t.c.u32(t.control(i) + 8) == 0xfffffffeu) pick = int(i);
            require(pick >= 0 && t.hit(pick) == pick, "Compare Players: Back is not under its own middle");
            std::vector<std::uint8_t> bytes;
            const auto rng = random_state(t.s);
            const auto result = std::int32_t(t.invoke(t.c.u32(t.c.u32(t.history() + 8)), {unsigned(pick)}));
            for (unsigned shift : {24u, 16u, 8u, 0u}) bytes.push_back(std::uint32_t(result) >> shift);
            for (const auto at : {first, second}) { const auto part = t.s.memory.copy_out(at, 0x70); bytes.insert(bytes.end(), part.begin(), part.end()); }
            // The builders draw from the generator, so the states of two passes differ; the handler must draw nothing.
            bytes.push_back(rng == random_state(t.s));
            return bytes;
        };
        std::vector<std::uint8_t> baseline;
        for (const bool adaptive : {false, true}) {
            select_new_screens(adaptive);
            try {
                open();
                t.check_gate(adaptive, "Compare Players gate disagrees with preference");
                if (adaptive) {
                    // Both slots must hold real players, in the table view.
                    for (const auto at : {first_at, second_at}) {
                        const auto person = c.u32(at), record = c.u32(person + 0x14);
                        c.put32(at, 0);
                        require(!adaptive_screen_available(t.s, 0x1038e350), "Compare Players passed with an empty slot");
                        c.put32(at, person);
                        c.put32(person + 0x14, 0);
                        require(!adaptive_screen_available(t.s, 0x1038e350), "Compare Players passed with a person who is no player");
                        c.put32(person + 0x14, record);
                    }
                    t.set_value(4, 1);
                    require(!adaptive_screen_available(t.s, 0x1038e350), "Compare Players passed in its text view");
                    t.set_value(4, 0);
                    require(adaptive_screen_available(t.s, 0x1038e350), "Restored comparison no longer passes its gate");
                }
                std::vector<std::uint8_t> old;
                const auto build = [&](GuiCanvas size) {
                    t.s.memory.clear(c.sp() - 0x10000, 0x10000);
                    t.rebuild(size);
                    old = t.layout(records, "Compare Players");
                    if (!adaptive || size.original()) {
                        require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Classic Compare Players changed");
                        return;
                    }
                    verify_compare_page(t, size, old, name);
                    std::vector<std::uint8_t> boxes, again;
                    const auto sample = [&](std::vector<std::uint8_t>& out) {
                        out.clear();
                        for (unsigned k = 0; k < t.controls(); ++k) {
                            const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end());
                        }
                    };
                    sample(boxes);
                    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
                    sample(again);
                    require(again == boxes, "Compare Players redraw lost the layout's control bounds");
                };
                if (!adaptive) build({800, 600});
                else {
                    for (const auto size : transfer_canvases()) build(size);
                    const GuiCanvas canvas{1280, 900};
                    build(canvas);
                    const auto verify = [&] { verify_compare_page(t, canvas, old, name); };
                    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
                    verify();
                    const auto put_rect = [&](unsigned at, ScreenRect r) {
                        c.put32(at, r.left); c.put32(at + 4, r.top); c.put32(at + 8, r.right); c.put32(at + 12, r.bottom);
                    };
                    // Mutants: each geometric promise, broken in the guest, must be refused by the checker.
                    put_rect(t.grid(0), {100, 10, 790, 70});
                    require_rejected(verify, "title left at its classic width"); restore();
                    for (unsigned k = 0; k < t.controls(); ++k) {
                        const auto at = t.control(k);
                        if (c.i16(at + 0x72) < 0 && display_word(old, 0xba864 + k * 0x17c + 0x10) == 110 && display_word(old, 0xba864 + k * 0x17c + 0x14) == 515) {
                            put_rect(at + 0x10, {110, 515, 780, 545});
                            require_rejected(verify, "positions line left at its classic row"); restore();
                        }
                    }
                    {   // the largest table keeps its classic height, the footer stays at the bottom row, a row climbs onto another
                        unsigned widest = 0; int tallest = 0;
                        for (unsigned k = 0; k < t.grids(); ++k) {
                            const auto box = t.rect(t.grid(k));
                            if (box.left > 100 && box.height() > tallest && box.right - box.left > 300 && box.top >= 115 && box.top < 700) { widest = k; tallest = box.height(); }
                        }
                        const auto box = t.rect(t.grid(widest));
                        put_rect(t.grid(widest), {box.left, box.top, box.right, box.bottom + 40});
                        require_rejected(verify, "a table taller than its rows allow"); restore();
                        put_rect(t.grid(widest), {110, box.top, 780, box.bottom});
                        require_rejected(verify, "a table left at its classic width"); restore();
                        bool done = false;
                        for (unsigned k = 0; k < t.grids() && !done; ++k)
                            if (c.u8(t.grid(k) + 0xbb0) == 2 && c.u8(t.grid(k) + 0xbb1) == 1 && t.rect(t.grid(k)).left > 100 && t.rect(t.grid(k)).top > 600) {
                                put_rect(t.grid(k), {100, canvas.height - 45, 1270, canvas.height - 10}); done = true;
                            }
                        require(done, "Compare Players fixture found no footer to mutate");
                        require_rejected(verify, "footer left at the bottom row"); restore();
                    }
                    {   // the season heading or a centred text stays at its classic bounds
                        bool done = false;
                        for (unsigned k = 0; k < t.controls() && !done; ++k) {
                            const unsigned old_at = 0xba864 + k * 0x17c;
                            if (c.i16(t.control(k) + 0x72) < 0 || display_word(old, old_at + 0x28) <= 0) continue;
                            c.put32(t.control(k) + 0x28, display_word(old, old_at + 0x28));
                            c.put32(t.control(k) + 0x2c, display_word(old, old_at + 0x2c)); done = true;
                        }
                        require(done, "Compare Players fixture found no text with its own bounds to mutate");
                        require_rejected(verify, "text left at classic bounds"); restore();
                    }
                    verify();
                }
                const auto result = outcome();
                if (!adaptive) baseline = result;
                else require(result == baseline, "Adaptive Compare Players changed the original Back outcome");
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string("Compare Players ") + name + (adaptive ? " adaptive: " : " original: ") + e.what());
            }
        }
        std::cout << "compare players " << name << ": tables, original input, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

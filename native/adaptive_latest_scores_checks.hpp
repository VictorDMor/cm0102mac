// MATCH_SCREENS' Latest Scores screen (builder 0x1028ee30, opened by 0x1028eca0 for one group of the match day's queue,
// handler 0x1028ef40 with the screen's own commands in 0x10299ec0: 5 chooses a sublist, 6/8 turn the page, 7 toggles
// the automatic paging). The ref-week capture is not on a match day, so the queue is built by the game's own constructor
// 0x101cb060 for the capture's date (Thursday 10th, the afternoon and evening slots hold fixtures) and attached as the
// match day does it: *(toc-0x7420) is the queue and queue+0x38 the entry of the manager's own match. Needs TransferScene
// (adaptive_transfer_status_checks.hpp) and display_word.
struct LatestQueue { unsigned queue = 0, group = 0; };

inline LatestQueue open_latest_scores(TransferScene& t, unsigned part, unsigned group_index, bool switcher) {
    auto& c = t.c;
    const auto slot = c.toc(-0x7420), date = c.toc(-0x7b80);
    const auto saved_part = c.u8(date + 4);
    c.put8(date + 4, part);
    const auto queue = allocate(t.s, 0x3c, true);
    t.invoke(0x101cb060, {queue, date, part});
    c.put8(date + 4, saved_part);
    require(c.u32(queue + 0x18) > group_index && c.u32(queue + 0x24), "The match day's queue has no such group");
    c.put32(slot, queue);
    c.put32(queue + 0x38, c.u32(queue + 0x1c));
    // The drop-down that chooses between the match day's groups lists those 0x101cc810 marks as the manager's concern
    // (group +0xd, sublist +0x14, counted in queue +0x2c sublists and +0x2d groups); it exists from two groups on.
    if (switcher) {
        for (unsigned i = 0; i < c.u32(queue + 0x18); ++i) c.put8(c.u32(queue + 0x10) + i * 0x20 + 0xd, 1);
        for (unsigned i = 0; i < c.u32(queue + 0xc); ++i) c.put8(c.u32(queue + 4) + i * 0x18 + 0x14, 1);
        c.put8(queue + 0x2c, c.u32(queue + 0xc)); c.put8(queue + 0x2d, c.u32(queue + 0x18));
        require(c.u32(queue + 0x18) >= 2, "The switcher needs two groups");
    }
    const auto group = c.u32(queue + 0x10) + group_index * 0x20;
    t.invoke(0x1028eca0, {t.instance, group});
    return {queue, group};
}

struct LatestShape { int body = -1, footer = -1; };

inline LatestShape latest_shape(TransferScene& t, GuiCanvas size) {
    LatestShape r;
    for (unsigned i = 0; i < t.grids(); ++i) {
        const auto box = t.rect(t.grid(i)); const auto at = t.grid(i);
        if (t.c.u8(at + 0xbb0) == 4 && t.c.u32(at + 0x18) == 2 && box.top == 145 && box.height() >= 390) r.body = int(i);
        else if (t.c.u8(at + 0xbb0) == 2 && t.c.u8(at + 0xbb1) == 1 &&
                 (box == ScreenRect{100, 555, 790, 590} || box == ScreenLayout{size}.footer() ||
                  (box.top == size.height - 45 && box.bottom == size.height - 10))) r.footer = int(i);
    }
    return r;
}

// Every property the layout promises, read from the guest after it ran. `old` is the display image from before.
inline void verify_latest_scores(TransferScene& t, GuiCanvas size, const LatestShape& shape, const std::vector<std::uint8_t>& old, bool switcher, bool headed) {
    auto& c = t.c;
    const ScreenLayout shell{size};
    auto content = shell.content(145); content.bottom -= 10;
    const int width = std::min(1320, content.width()), left = content.left + (content.width() - width) / 2;
    const auto panel = t.rect(t.grid(shape.body)), footer = t.rect(t.grid(shape.footer));
    const auto old_panel = ScreenRect{display_word(old, 4 + shape.body * 0xbf0), display_word(old, 8 + shape.body * 0xbf0),
                                      display_word(old, 12 + shape.body * 0xbf0), display_word(old, 16 + shape.body * 0xbf0)};
    require(old_panel == ScreenRect{110, 145, 780, 535}, "Latest Scores: the original list is not at 110,145-780,535");
    require(panel != old_panel || (size.width == 800 && size.height == 600), "Latest Scores: layout did not run, the list stays at classic coordinates");
    require(panel.left == left && panel.right == left + width && panel.top == 145 && panel.right <= size.width - 20,
            "Latest Scores: list is not bounded and centered");
    require(panel.height() >= old_panel.height() && panel.height() <= std::max(old_panel.height(), int(c.u8(t.grid(shape.body) + 0xbb1)) * 28 + 16) &&
            panel.bottom <= content.bottom, "Latest Scores: list height invalid");
    require(footer == ScreenRect{panel.right - 2 * ui::button_width(0), size.height - 45, panel.right, size.height - 10} &&
            c.u8(t.grid(shape.footer) + 0xbb2) == 1 && c.u8(t.grid(shape.footer) + 0xbb3) == 1,
            "Latest Scores: footer is not compact, equal and right-aligned to the list");
    // The builder fixes the rows of a page (history slot 15 reads them): the layout may not change capacity or scroll state.
    const unsigned at_old = 4 + unsigned(shape.body) * 0xbf0;
    for (unsigned field : {0xbb0u, 0xbb1u, 0xbefu, 0x14u, 0x15u, 0x16u, 0x17u, 0x1fcu, 0x1fdu, 0x1feu, 0x1ffu})
        require(old[at_old + field] == c.u8(t.grid(shape.body) + field), "Latest Scores: row count or scroll state changed");
    const int lead = panel.left - old_panel.left, trail = panel.right - old_panel.right;
    unsigned buttons = 0, title = 0, subtitle = 0, switchers = 0, pagers = 0, headings = 0;
    int first_button_right = -1;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i); const unsigned old_at = 0xba864 + i * 0x17c;
        const int owner = c.i16(at + 0x72);
        const auto box = t.rect(at + 0x10);
        const ScreenRect before{display_word(old, old_at + 0x10), display_word(old, old_at + 0x14), display_word(old, old_at + 0x18), display_word(old, old_at + 0x1c)};
        if (owner == shape.body) {
            const int old_left = display_word(old, old_at + 0x28), old_right = display_word(old, old_at + 0x2c);
            if (old_left == 125 && old_right > old_left) {
                ++headings;
                require(c.i32(at + 0x28) == old_left + lead && c.i32(at + 0x2c) == old_right + lead, "Latest Scores: heading text bounds stayed behind");
            } else if (box.right > box.left) {
                require(box.left >= panel.left && box.right <= panel.right && box.top >= panel.top && box.bottom <= panel.bottom,
                        "Latest Scores: list cell outside the list");
            }
        } else if (owner == shape.footer) {
            ++buttons;
            require(box.left >= footer.left && box.right <= footer.right && box.top == footer.top && box.bottom == footer.bottom && box.width() >= 100,
                    "Latest Scores: footer button outside the footer");
            if (first_button_right < 0) first_button_right = box.right;
            else require(std::abs((box.width()) - (first_button_right - footer.left)) <= 1 && first_button_right <= box.left && box.right == footer.right,
                         "Latest Scores: footer buttons unequal, overlapping or not flush");
        } else if (owner < 0) {
            const auto mirrored = [&](ScreenRect expected, const char* what) {
                require(box == expected, what);
                if (display_word(old, old_at + 0x28) == before.left && display_word(old, old_at + 0x2c) == before.right)
                    require(c.i32(at + 0x28) == box.left && c.i32(at + 0x2c) == box.right, "Latest Scores: text bounds stayed behind");
            };
            if (before == ScreenRect{100, 10, 790, 70} || before == shell.title()) { ++title; mirrored({panel.left - 10, 10, panel.right + 10, 70}, "Latest Scores: title does not follow the list"); }
            else if (before == ScreenRect{100, 80, 790, 125}) { ++subtitle; mirrored({panel.left - 10, 80, panel.right + 10, 125}, "Latest Scores: competition name does not follow the list"); }
            else if (before == ScreenRect{145, 80, 640, 125}) {
                mirrored({panel.left + 35, 80, panel.right - 140, 125}, "Latest Scores: competition link does not follow the list");
                require(t.hit(i) == int(i), "Latest Scores: competition link missed its bounds");
            } else if (before == ScreenRect{105, 85, 120, 105}) {
                ++switchers; mirrored({before.left + lead, 85, before.right + lead, 105}, "Latest Scores: sublist drop-down does not follow the list edge");
            } else if (before.top == 85 && before.bottom == 105 && before.left >= 666 && before.right <= 785) {
                ++pagers;
                mirrored({before.left + trail, 85, before.right + trail, 105}, "Latest Scores: pager does not follow the list's right edge");
                require(box.right <= panel.right + 5 && t.hit(i) == int(i), "Latest Scores: pager control missed or outside the band");
            } else if (before.left >= 90 && before.top >= 10) {
                require(box == before, "Latest Scores: an unrelated standalone control moved");
            }
        }
    }
    require(buttons == 2 && title == 1 && subtitle == 1 && pagers == 3 && switchers == (switcher ? 1u : 0u) && headings >= (headed ? 1u : 0u),
            ("Latest Scores: controls missing: buttons=" + std::to_string(buttons) + " title=" + std::to_string(title) + " subtitle=" + std::to_string(subtitle) +
             " pagers=" + std::to_string(pagers) + " switchers=" + std::to_string(switchers) + " headings=" + std::to_string(headings)).c_str());
}

void latest_scores_builder(const char* path) {
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist");
    struct Scenario { const char* name; unsigned part, group; bool switcher, headed; };
    // Evening slot: three groups of 6, 6 and 6 entries; afternoon slot: one group of one fixture.
    const Scenario scenarios[]{{"first group of the evening", 2, 0, false, false}, {"second group, group drop-down", 2, 1, true, false},
                               {"third group", 2, 2, false, false}, {"single fixture", 1, 0, false, true}};
    for (unsigned scenario = 0; scenario < std::size(scenarios); ++scenario) {
        if (const char* only = std::getenv("LATEST_ONLY"); only && unsigned(std::atoi(only)) != scenario) continue;
        std::vector<std::uint8_t> baseline;
        unsigned guest_pc = 0;
        for (bool adaptive : {false, true}) {
            try {
                select_new_screens(adaptive);
                TransferScene t(path, temp.path);
                auto& c = t.c;
                struct PcWatch { State& s; unsigned& out; ~PcWatch() { out = s.pc; } } watch{t.s, guest_pc};
                const auto& sc = scenarios[scenario];
                const auto [queue, group] = open_latest_scores(t, sc.part, sc.group, sc.switcher);
                require(t.builder() == 0x1028ee30 && c.u32(c.u32(t.history() + 8)) == 0x1028ef40, "Latest Scores opener/handler changed");
                require(t.value(14) == group, "Latest Scores opener did not store its group");
                bool on = adaptive;
                const auto records = [&] {
                    auto bytes = t.records();
                    const auto append = [&](unsigned at, unsigned size) {
                        if (at && size) { const auto part = t.s.memory.copy_out(at, size); bytes.insert(bytes.end(), part.begin(), part.end()); }
                    };
                    append(queue, 0x3c); append(c.u32(queue + 4), c.u32(queue + 0xc) * 0x18);
                    append(c.u32(queue + 0x10), c.u32(queue + 0x18) * 0x20);
                    append(c.u32(queue + 0x1c), c.u32(queue + 0x24) * 0x6c);
                    append(c.toc(-0x7b80), 8);
                    for (unsigned i = 0; i < c.u32(queue + 0x24); ++i) {
                        const auto fixture = c.u32(c.u32(queue + 0x1c) + i * 0x6c);
                        append(fixture, 0x50); if (fixture) { append(c.u32(fixture + 0x1c), 0x248); append(c.u32(fixture + 0x20), 0x248); }
                    }
                    return bytes;
                };
                // The screen's own refresh (0x102988f0) sends fresh heading bounds, measured from the original list edge.
                const auto refresh = [&] { t.invoke(0x102988f0, {}); };
                LatestShape shape;
                std::vector<std::uint8_t> old;
                GuiCanvas current{800, 600};
                const auto draw = [&] { for (unsigned i = 0; i < t.grids(); ++i) { t.invoke(0x10714630, {t.grid(i)}); t.invoke(0x10714110, {t.grid(i), 0}); } };
                const auto verify = [&] { verify_latest_scores(t, current, shape, old, sc.switcher, sc.headed); };
                const auto build = [&](GuiCanvas size) {
                    current = size;
                    t.check_gate(on, "Latest Scores gate disagrees with preference");
                    // The game runs the layout on the fresh grids, before the first draw measures them.
                    require(t.s.platform->resize_gui_canvas(t.s, size), "Latest Scores resize failed");
                    t.invoke(0x10719560, {t.display, 1, 0}); t.invoke(t.builder(), {});
                    shape = latest_shape(t, size);
                    require(shape.body >= 0 && shape.footer >= 0, "Original Latest Scores panels absent");
                    old = t.layout(records, "Latest Scores");
                    if (!on || size.original()) { require(t.s.memory.copy_out(t.display, 0x129da8) == old, "Classic Latest Scores changed"); draw(); return; }
                    draw();
                    verify();
                };
                const GuiCanvas canvas = adaptive ? GuiCanvas{1600, 1000} : GuiCanvas{800, 600};
                build(canvas);
                if (adaptive) {
                    // The gate: a group that is not one of the queue's, a queue without the manager's entry or with an unreadable fixture, a
                    // secondary group and a network session all keep the classic geometry.
                    const auto group_at = t.value(14), queue_slot = c.toc(-0x7420);
                    const auto declined = [&](const char* what, const std::function<void()>& damage, const std::function<void()>& repair) {
                        damage(); const bool available = adaptive_screen_available(t.s, 0x1028ee30); repair();
                        require(!available, (std::string("Latest Scores gate accepted ") + what).c_str());
                    };
                    declined("no group", [&] { t.set_value(14, 0); }, [&] { t.set_value(14, group_at); });
                    declined("a misaligned group", [&] { t.set_value(14, group_at + 4); }, [&] { t.set_value(14, group_at); });
                    declined("a group outside the queue", [&] { t.set_value(14, c.u32(queue + 0x10) + c.u32(queue + 0x18) * 0x20); }, [&] { t.set_value(14, group_at); });
                    declined("no queue", [&] { c.put32(queue_slot, 0); }, [&] { c.put32(queue_slot, queue); });
                    declined("a queue without the manager's entry", [&] { c.put32(queue + 0x38, 0); }, [&] { c.put32(queue + 0x38, c.u32(queue + 0x1c)); });
                    const auto first = c.u32(group_at + 4), last = c.u32(group_at + 8);
                    declined("a reversed range", [&] { c.put32(group_at + 4, last + 1); }, [&] { c.put32(group_at + 4, first); });
                    declined("a range past the entries", [&] { c.put32(group_at + 8, c.u32(queue + 0x24)); }, [&] { c.put32(group_at + 8, last); });
                    const auto fixture = c.u32(c.u32(queue + 0x1c) + first * 0x6c);
                    declined("a missing first fixture", [&] { c.put32(c.u32(queue + 0x1c) + first * 0x6c, 0); }, [&] { c.put32(c.u32(queue + 0x1c) + first * 0x6c, fixture); });
                    require(adaptive_screen_available(t.s, 0x1028ee30), "Latest Scores gate rejected the repaired queue");
                    for (const auto size : transfer_canvases()) build(size);
                    build(canvas);
                    // The original refresh runs through the display interpreter: headings keep the laid-out bounds.
                    refresh(); draw(); verify();
                    // The original in-place redraw keeps the layout's bounds.
                    std::vector<std::uint8_t> boxes, again;
                    const auto sample = [&](std::vector<std::uint8_t>& out) {
                        out.clear();
                        for (unsigned k = 0; k < t.controls(); ++k) { const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end()); }
                    };
                    sample(boxes);
                    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
                    sample(again);
                    require(again == boxes, "Latest Scores redraw lost the layout's control bounds");
                    // Mutants: each geometric promise, broken in the guest, must be refused by the same checker.
                    const auto saved_display = t.s.memory.copy_out(t.display, 0x129da8);
                    const auto refused = [&](const char* mutant, const std::function<void()>& damage) {
                        damage();
                        bool rejected = false;
                        try { verify(); } catch (const std::runtime_error&) { rejected = true; }
                        t.s.memory.copy_in(t.display, saved_display);
                        require(rejected, (std::string("Latest Scores checker accepted mutant: ") + mutant).c_str());
                    };
                    verify();
                    const auto control_with = [&](const std::function<bool(unsigned)>& wanted) {
                        for (unsigned k = 0; k < t.controls(); ++k) if (wanted(k)) return int(k);
                        throw std::runtime_error("Latest Scores fixture found no control to mutate");
                    };
                    const auto move = [&](unsigned k, int dx) {
                        const auto at = t.control(k);
                        c.put32(at + 0x10, c.i32(at + 0x10) + dx); c.put32(at + 0x18, c.i32(at + 0x18) + dx);
                        c.put32(at + 0x28, c.i32(at + 0x28) + dx); c.put32(at + 0x2c, c.i32(at + 0x2c) + dx);
                    };
                    refused("list left at classic coordinates", [&] {
                        const auto at = t.grid(shape.body); c.put32(at, 110); c.put32(at + 4, 145); c.put32(at + 8, 780); c.put32(at + 12, 535);
                    });
                    refused("list a pixel off center", [&] { const auto at = t.grid(shape.body); c.put32(at, c.i32(at) + 1); c.put32(at + 8, c.i32(at + 8) + 1); });
                    refused("footer drifted", [&] { const auto at = t.grid(shape.footer); c.put32(at, c.i32(at) - 5); });
                    refused("footer weights unequal", [&] { c.put8(t.grid(shape.footer) + 0xbb2, 2); });
                    refused("pager left at its classic place", [&] {
                        move(unsigned(control_with([&](unsigned k) { return c.u32(t.control(k) + 8) == 8 && c.i16(t.control(k) + 0x72) < 0; })), 780 - t.rect(t.grid(shape.body)).right);
                    });
                    refused("title at its classic width", [&] {
                        const auto k = control_with([&](unsigned i) { return t.rect(t.control(i) + 0x10).top == 10 && c.i16(t.control(i) + 0x72) < 0 && c.i32(t.control(i) + 0x30) == 10; });
                        const auto at = t.control(unsigned(k)); c.put32(at + 0x18, 790); c.put32(at + 0x2c, 790);
                    });
                    const auto exists = [&](const std::function<bool(unsigned)>& wanted) {
                        for (unsigned k = 0; k < t.controls(); ++k) if (wanted(k)) return true;
                        return false;
                    };
                    const auto link = [&](unsigned i) { return c.u32(t.control(i) + 8) == 2000 && c.i16(t.control(i) + 0x72) < 0 && t.rect(t.control(i) + 0x10).top == 80; };
                    // Only the competitions with their own screen carry the invisible link over the name.
                    if (exists(link))
                        refused("competition link left at its classic width", [&] {
                            const auto at = t.control(unsigned(control_with(link))); c.put32(at + 0x18, 640); c.put32(at + 0x2c, 640);
                        });
                    if (sc.headed) refused("heading text bounds not carried", [&] {
                        const auto k = control_with([&](unsigned i) { return c.i16(t.control(i) + 0x72) == shape.body && c.i32(t.control(i) + 0x28) > 125 && c.i32(t.control(i) + 0x2c) > c.i32(t.control(i) + 0x28); });
                        const auto at = t.control(unsigned(k)); c.put32(at + 0x28, c.i32(at + 0x28) - 75); c.put32(at + 0x2c, c.i32(at + 0x2c) - 75);
                    });
                    refused("a list cell outside the list", [&] {
                        const auto k = control_with([&](unsigned i) { return c.i16(t.control(i) + 0x72) == shape.body && c.u32(t.control(i) + 8) == 2005; });
                        move(unsigned(k), 4000);
                    });
                    if (sc.switcher) {
                        const auto k = control_with([&](unsigned i) { return c.i16(t.control(i) + 0x72) < 0 && t.rect(t.control(i) + 0x10).top == 85 && t.rect(t.control(i) + 0x10).width() == 15; });
                        refused("drop-down left at its classic place", [&] { move(unsigned(k), -75); });
                    }
                    verify();
                }
                // The screen's own commands through its original handler: same history, records and RNG in both runs.
                std::vector<std::uint8_t> outcome;
                // The commands change the history node (page, automatic paging) by design: it is compared slot by slot below.
                const auto without_history = [&] { auto bytes = records(); std::fill_n(bytes.begin() + 0x70 + 0x64 + 0x248, 0x110, 0); return bytes; };
                const auto saved = without_history();
                for (const unsigned action : {8u, 6u, 7u, 7u}) {
                    const int i = t.find(action);
                    require(i >= 0 && t.hit(i) == i, "Latest Scores pager control missing");
                    const auto result = std::int32_t(t.invoke(0x10299ec0, {unsigned(i)}));
                    for (unsigned shift : {24u, 16u, 8u, 0u}) outcome.push_back(std::uint32_t(result) >> shift);
                    for (unsigned slot : {0xeu, 0x11u, 0x12u, 0x13u}) for (unsigned shift : {24u, 16u, 8u, 0u}) outcome.push_back(t.value(slot) >> shift);
                    require(without_history() == saved, "Latest Scores command changed records");
                    build(canvas);
                }
                if (!adaptive) baseline = outcome;
                else require(outcome == baseline, "Adaptive Latest Scores changed the original command outcome");
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string("Latest Scores ") + scenarios[scenario].name + (adaptive ? " adaptive: " : " original: ") + e.what() + " (guest pc " + hex_address(guest_pc) + ")");
            }
        }
        std::cout << "latest scores " << scenario << " (" << scenarios[scenario].name << "): list, switcher, pager and footer geometry, original input, records/RNG and guest ABI preserved" << std::endl;
    }
    initialize_new_screens();
}

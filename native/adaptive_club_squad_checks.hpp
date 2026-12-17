// A refusal after reading the whole table or measuring its fonts must
// leave the recipe exactly the builder's input, even for an invalid link.
void check_squad_declines(guest::Cpu& c, unsigned display, unsigned grid) {
    const GuestScreen screen{c, display};
    const auto decline = [&](GuiCanvas canvas, std::string_view reason) {
        const auto before = c.s.memory.copy_out(display, 0x129da8);
        ui::clear_last_decline();
        require(!layout_club_squad(c.s, display, canvas) && ui::last_decline().reason == reason,
                "Malformed squad accepted or declined for the wrong reason");
        require(c.s.memory.copy_out(display, before.size()) == before, "Declined squad touched the original display");
        ui::clear_last_decline();
    };
    const auto first = c.u16(grid + 0x212);
    c.put16(grid + 0x212, ui::control_count(screen));
    decline({1280, 900}, "invalid index");
    c.put16(grid + 0x212, first);
    unsigned profile = 0;
    for (unsigned i = 0; i < c.u16(grid + 0xb74); ++i) {
        const auto at = screen.control(c.u16(grid + 0x212 + 2 * i));
        if (c.u32(at + 8) == 0x7d7 || c.u32(at + 8) == 0x7dc) profile = at;
    }
    require(profile && c.u32(profile + 0x48), "Missing squad profile for decline check");
    const auto player = c.u32(profile + 0x48);
    c.put32(profile + 0x48, 0);
    decline({1280, 900}, "unknown link");
    c.put32(profile + 0x48, player);
    decline({799, 600}, "too small");
}

// The general text fit comparison cannot see columns that do not exist
// at 800x600. Measure all visible cells in the new table and its toolbar
// after AutoGrid has published their hit boxes, including new controls.
void check_squad_labels(guest::Cpu& c, unsigned display, unsigned body) {
    GuiGuestScope scope(c.s);
    c.set(1, c.sp() - 0x400);
    const GuestScreen screen{c, display};
    const auto area = screen.grid(body);
    const auto first = c.u32(area + 0x1fc);
    for (unsigned i = 0; i < ui::control_count(screen); ++i) {
        const auto at = screen.control(i);
        const auto owner = c.i16(at + 0x72);
        if (owner >= 0 && c.i16(screen.grid(owner) + 0x20e) != -1) continue;
        if (owner == int(body) && (c.u32(at + 0x24) < first || c.u32(at + 0x24) >= first + screen.rows(area))) continue;
        const auto box = screen.rect(at + 0x10);
        if (box.left < 110 || box.top < 125 || box.top >= screen.rect(area).bottom || !c.u8(at + 0x78)) continue;
        const auto font = c.u16(at + 0x6e);
        c.set({{3, font}, {4, at + 0x78}});
        c.call(0x1076d1e0, 0xfffffff0);
        const int pixels = std::int16_t(c.r(3));
        c.set(3, font);
        c.call(0x1076d470, 0xfffffff0);
        const auto margin = c.i16(at + 0x74) >= 0 ? 16 : 0;
        if (pixels + margin > box.width() + 1 || int(c.r(3)) > box.height() + 1)
            throw std::runtime_error("Clipped squad label at control " + std::to_string(i) + " in grid " +
                                     std::to_string(owner) + " requires " + std::to_string(pixels + margin) + "x" +
                                     std::to_string(c.r(3)) + " in " + std::to_string(box.width()) + "x" +
                                     std::to_string(box.height()));
    }
}

// The game dispatches by control index, including indices stashed in
// popups and by the drag monitor. A second column may change its row and
// field, but the target of the old control at every index must survive.
using SquadAction = std::pair<unsigned, unsigned>;
void check_squad_layout(guest::Cpu& c, unsigned display, unsigned body, const std::vector<SquadAction>& previous,
                        const std::vector<SquadAction>& current) {
    const GuestScreen screen{c, display};
    const auto area = screen.grid(body);
    require(current.size() > previous.size() && std::equal(previous.begin(), previous.end(), current.begin()),
            "Club controls were reindexed");
    unsigned quick = 0, players = 0;
    for (unsigned i = 0; i < current.size(); ++i) {
        const auto at = screen.control(i);
        const auto [action, value] = current[i];
        if (i >= previous.size()) {
            if (action == 0) continue;
            require(c.i16(at + 0x72) == -1 && (action == 7 || action == 8 || action == 12),
                    "Unknown club action added");
            require((action == 12 && (value == 1 || value == 2)) ||
                        std::ranges::find(previous, current[i]) != previous.end(),
                    "Club shortcut bypassed the original choices");
            if (action == 8) ++quick;
        } else if (c.i16(at + 0x72) == int(body) && (action == 0x7d7 || action == 0x7dc)) {
            require(c.u32(at + 0x20) == 2 && c.u32(at + 0x24) == players++, "Player order broke across former columns");
        }
    }
    require(quick >= 5 && quick <= 8 && players && c.u32(area + 0x10) == 0 && c.u32(area + 0x14) + 1 == players,
            "Club list count or filters missing");
    require(screen.rows(area) >= 8 && screen.rows(area) <= 30 && screen.rect(area).height() >= screen.rows(area) * 21,
            "Club list row height");
    require(bool(c.u8(area + 0xbef)) == (players > screen.rows(area)), "Hidden squad rows or unnecessary scrollbar");
}

// Around the layout only, after the builder has refreshed medical data.
// The read-only overview must not perform a second update, alter anyone's
// positions, consume random numbers or leave its word buffer in the game.
struct SquadRecords {
    std::vector<std::pair<unsigned, std::vector<std::uint8_t>>> blocks;
    std::vector<std::uint8_t> random;
    void remember(guest::Cpu& c, unsigned history, unsigned display, unsigned grid) {
        const auto add = [&](unsigned at, unsigned size) {
            if (at) blocks.emplace_back(at, c.s.memory.copy_out(at, size));
        };
        // Turning two halves into a list must not flatten the club tabs,
        // popup buttons, lineup, status colours or disabled players.
        const GuestScreen page{c, display};
        for (unsigned i = 0; i < ui::control_count(page); ++i) {
            const auto at = page.control(i);
            const auto action = c.u32(at + 8);
            if (action == 12 || action == 13 || action == 14) continue; // selected heading
            add(at + 0x38, 4);
            add(at + 0x6a, 4);
            add(at + 0x70, 2);
        }
        random = random_state(c.s);
        add(history, 0x114);
        add(c.toc(-0x7bb8), 256);
        add(c.u32(history + 0x14), 0x248);
        const auto medical = c.u32(c.toc(-0x7ba0));
        // Cover every row, including records with no visible status cell.
        if (medical) add(c.u32(medical), c.u32(c.toc(-0x7be4)) * 0x24);
        for (unsigned i = 0; i < c.u16(grid + 0xb74); ++i) {
            const auto at = display + 0xba864 + c.u16(grid + 0x212 + i * 2) * 0x17c;
            if (c.u32(at + 8) != 0x7d7 && c.u32(at + 8) != 0x7dc) continue;
            const auto staff = c.u32(at + 0x48);
            add(staff, 0x70);
            add(c.u32(staff + 0x14), 0x46);
        }
    }
    void verify(const State& s) const {
        if (blocks.empty()) return;
        for (const auto& [at, before] : blocks)
            require(s.memory.copy_out(at, before.size()) == before,
                    "Club layout changed an original control style, history, records or a shared text buffer");
        require(random_state(s) == random, "Club layout consumed randomness");
    }
};

// The Mac draws vector controls over the photograph. A popup can restore
// the same opaque button over different hidden backing pixels. Verify
// the composed result, including its text, as well as the guest bitmap.
std::vector<std::uint8_t> squad_render(const NativeDrawing& scene, unsigned scale) {
    const unsigned w = scene.width * scale, h = scene.height * scale;
    std::vector<std::uint8_t> rgba(w * h * 4);
    require(scene.background.size() == std::size_t(scene.width) * scene.height * 4, "Club background size");
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const auto origin = (y / scale * scene.width + x / scale) * 4;
            const auto to = (y * w + x) * 4;
            std::copy_n(scene.background.data() + origin + 1, 3, rgba.data() + to);
            rgba[to + 3] = 255;
        }
    const auto colors = CGColorSpaceCreateDeviceRGB();
    const auto context = CGBitmapContextCreate(rgba.data(), w, h, 8, w * 4, colors, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(colors);
    require(context, "Squad backing context");
    CGContextTranslateCTM(context, 0, h);
    CGContextScaleCTM(context, scale, -double(scale));
    draw_native_shapes(context, scene);
    CGContextRelease(context);
    return rgba;
}

// Use the real control monitor and CLUB_SCREENS action handler on a
// disposable copy. Inspect their targets, rather than inferring that a
// relocated hit rectangle selects the player painted there.
void check_squad_input(guest::Cpu& c, unsigned display, unsigned history, const auto& invoke, const auto& build) {
    const GuestScreen page{c, display};
    const auto setting = [&](unsigned n) { return c.u32(history + 0x14 + n * 8); };
    const auto table = [&] { return page.grid(setting(11)); };
    const auto count = [&]() -> unsigned { return c.u16(table() + 0xb74) ? c.u32(table() + 0x14) + 1 : 0; };
    const auto offset = [&] { return invoke(0x107145b0, {table()}); };
    const auto find = [&](const auto& matches) {
        for (unsigned i = 0; i < ui::control_count(page); ++i) {
            const auto at = page.control(i);
            if (matches(at, c.i16(at + 0x72), c.u32(at + 8), c.u32(at + 0x48))) return i;
        }
        throw std::runtime_error("Squad monitor target missing");
    };
    const auto cell = [&](unsigned row, unsigned col) {
        return find([&](unsigned at, int owner, unsigned, unsigned) {
            return owner == int(setting(11)) && c.u32(at + 0x24) == row && c.u32(at + 0x20) == col;
        });
    };
    const auto player = [&](unsigned row) { return c.u32(page.control(cell(row, 2)) + 0x48); };
    const auto label = [&](unsigned row, unsigned col) {
        std::string result;
        const auto at = page.control(cell(row, col)) + 0x78;
        for (unsigned i = 0; i < 255 && c.u8(at + i); ++i) result.push_back(char(c.u8(at + i)));
        return result;
    };
    const auto shortcut = [&](unsigned action, unsigned value) {
        return find(
            [&](unsigned, int owner, unsigned a, unsigned v) { return owner == -1 && a == action && v == value; });
    };
    const auto move = [&](int x, int y) {
        c.put32(c.toc(-0x5c10), x);
        c.put32(c.toc(-0x5c14), y);
    };
    const auto point = [&](unsigned index) {
        const auto box = page.rect(page.control(index) + 0x10);
        require(box.width() > 0 && box.height() > 0, "Hidden club control");
        move((box.left + box.right) / 2, (box.top + box.bottom) / 2);
    };
    const auto press = [&] {
        c.put8(c.toc(-0x7bac), 1);
        c.put8(c.toc(-0x5c0c), 0);
        return int(std::int16_t(invoke(c.u8(display) == 1 ? 0x1071aa10 : 0x1071a280, {display})));
    };
    const auto click = [&](unsigned index, int drop = -1) {
        point(index);
        int hit = press();
        if (hit == -1 && c.u8(display) == 3) {
            if (drop >= 0) {
                point(unsigned(drop));
                invoke(0x1071afc0, {display});
            }
            c.put8(c.toc(-0x7bac), 0);
            hit = std::int16_t(invoke(0x1071afc0, {display}));
            require(c.i16(page.control(index) + 0x76) == (drop >= 0 ? drop : int(index)),
                    "Squad drag ended on a different player");
        }
        require(hit == int(index), "Squad monitor dispatched a neighbouring control");
    };
    const auto dispatch = [&](unsigned index, int drop = -1) {
        click(index, drop);
        require(std::int32_t(invoke(0x10036f10, {index})) == -11, "Club command did not request a rebuild");
        build();
    };
    const auto filter = [&](unsigned mask) { dispatch(shortcut(8, mask)); };
    const auto check_hits = [&] {
        const auto first = offset(), last = first + page.rows(table());
        for (unsigned i = 0; i < ui::control_count(page); ++i) {
            const auto at = page.control(i);
            if (c.i16(at + 0x72) != int(setting(11)) || !c.u32(at + 8)) continue;
            const auto r = c.u32(at + 0x24);
            if (first <= r && r < last) click(i);
        }
    };
    const auto draw = [&] { invoke(0x10718fc0, {display, ~0u, ~0u, ~0u, ~0u}); };
    const auto open_menu = [&](unsigned action, unsigned value) {
        const auto option = find([&](unsigned, int owner, unsigned a, unsigned v) {
            return owner >= 0 && c.i16(page.grid(owner) + 0x20e) >= 0 && a == action && v == value;
        });
        const auto owner = c.i16(page.control(option) + 0x72);
        point(c.u16(page.grid(owner) + 0x20e));
        require(press() == -1 && c.u8(display) == 1 && c.i16(display + 0x12a930) == owner,
                "Club shortcut covered the original popup trigger");
        return option;
    };
    const auto popup = [&](unsigned action, unsigned value) { dispatch(open_menu(action, value)); };
    const auto saved_frame = [&] {
        const auto pixels = c.toc(-0x3564);
        auto* observer = dynamic_cast<NativeDrawingObserver*>(c.s.memory.observer);
        require(observer, "Missing Mac drawing observer");
        const auto scene = observer->snapshot(c.s, pixels);
        require(scene && !scene->shapes.empty(), "No vector content on the squad screen");
        return std::pair{c.s.memory.copy_out(pixels, c.u16(c.r(2) - 0x3566) * scene->height), scene};
    };
    const auto check_redraw = [&] {
        const auto partial = saved_frame();
        draw();
        const auto full = saved_frame();
        require(partial.first == full.first, "Squad repaint left a stale row or popup in the game");
        for (unsigned scale : {1u, 2u}) {
            const auto before = squad_render(*partial.second, scale);
            const auto after = squad_render(*full.second, scale);
            require(before.size() == after.size(), "Squad repaint changed the backing size");
            unsigned changes = 0;
            for (std::size_t i = 0; i < before.size(); ++i) {
                if (before[i] == after[i]) continue;
                ++changes;
                require(std::abs(int(before[i]) - int(after[i])) == 1, "Visible squad paint mismatch");
            }
            // Splitting a glyph clip at a saved rectangle's edge can
            // round a few antialiased channels by one level at 2x.
            require(changes <= (scale == 1 ? 0u : 12u), "Squad repaint changed visible pixels");
        }
    };
    require(c.s.platform->resize_gui_canvas(c.s, {1280, 900}), "Squad input canvas");
    build();
    draw();
    const auto initial = count(), filters = setting(24);
    require(initial > 1 && page.columns(table()) == 7, "Expected the default squad overview");
    const auto tab = page.control(find(
        [](unsigned, int owner, unsigned action, unsigned value) { return owner >= 0 && action == 2 && value == 1; }));
    const auto selected = [&](unsigned action, unsigned key, unsigned arrow = 0) {
        const auto ctl = page.control(shortcut(action, key));
        require(c.u32(ctl + 0x38) == c.u32(tab + 0x38) && c.u16(ctl + 0x6a) == c.u16(tab + 0x6a) &&
                    c.u16(ctl + 0x6c) == c.u16(tab + 0x6c) && c.u16(ctl + 0x70) == c.u16(tab + 0x70) &&
                    (c.u32(ctl + 0xc) & 0x60000) == arrow,
                "Squad selection lost its club tab style or sort arrow");
    };
    selected(8, 1);
    selected(12, 8, 0x20000);
    const auto normal = page.control(shortcut(12, 4));
    require(c.u32(normal + 0x38) == 0x30 && c.u16(normal + 0x6a) == c.u16(c.toc(-0x7bc4)) &&
                c.u16(normal + 0x70) == c.u16(c.toc(-0x7bc8)),
            "Squad header lost the original raised menu button");
    require(c.u16(page.control(cell(0, 4)) + 0x70) == c.u16(c.toc(-0x7bd8)) &&
                c.u16(page.control(cell(0, 6)) + 0x70) == c.u16(c.toc(-0x7bf4)),
            "Squad overview data ink");
    check_hits();
    for (unsigned mask : {2u, 4u, 8u, 16u}) {
        filter(mask);
        selected(8, mask);
        require((setting(24) & 31) == mask && count() > 0 && count() < initial, "Club position filter");
    }
    filter(1);
    require(count() == initial && setting(24) == filters, "All positions did not restore squad");
    filter(0x2000);
    require(count() == 0 && !c.u8(table() + 0xbef) && !offset(), "Empty club filter retained players or a scrollbar");
    draw();
    filter(0x800);
    require(count() == initial, "Could not clear the availability filter");
    filter(0x1000);
    require(count() == initial && setting(24) != filters, "Available filter did not apply");
    filter(0x800);
    popup(8, 0x40);
    require((setting(24) & 0x1e0) == 0x40 && count() < initial, "Original left-side filter");
    popup(8, 0x20);
    require(setting(24) == filters && count() == initial, "All sides did not restore squad");
    popup(12, 0x800000);
    require(setting(8) == 0x800000 && page.columns(table()) == 8 && !label(0, 7).empty(),
            "Missing average rating column");
    dispatch(shortcut(12, 4));
    selected(12, 4, 0x20000);
    const auto first = player(0);
    dispatch(shortcut(12, 4));
    selected(12, 4, 0x40000);
    require((setting(8) & 0x1000000) && player(0) != first, "Name order did not reverse");
    dispatch(shortcut(12, 0x4000));
    selected(12, 0x4000, 0x40000);
    require(c.i8(player(0) + 0x5d) >= c.i8(player(count() - 1) + 0x5d), "Age order");
    dispatch(shortcut(12, 8));
    filter(0x400);
    selected(8, 0x200); // the checked option now offers the command to exclude reserves
    const auto total = count();
    require(total > initial && total > page.rows(table()) && c.u8(table() + 0xbef), "Reserve inclusion or scrollbar");
    std::vector<std::pair<unsigned, std::string>> conditions;
    std::vector<std::string> names;
    for (unsigned r = 0; r < total; ++r) {
        conditions.emplace_back(player(r), label(r, 6));
        names.push_back(label(r, 2));
        require(label(r, 4) == std::to_string(c.i8(player(r) + 0x5d)), "Age for wrong player");
    }
    dispatch(shortcut(7, 0x1000));
    require(page.columns(table()) == 13 && count() == total, "Selection view lost filters or players");
    for (unsigned r = 0; r < total; ++r) {
        require(names[r] == label(r, 2), "Wide overview differs from the original full display name");
        require(conditions[r].first == player(r) && conditions[r].second == label(r, 6),
                "Condition disagrees with the game's selection view");
    }
    dispatch(shortcut(7, 1));
    filter(0x200);
    require(count() == initial && setting(24) == filters, "Excluding reserves did not restore squad");
    filter(0x400);
    draw();
    const auto page_down = [&] {
        const auto box = page.rect(table());
        move(box.right - 12, box.bottom - 32);
        require(press() == -1, "Scrollbar fired a player action");
    };
    page_down();
    require(offset() == page.rows(table()), "Page-down skipped or repeated a row");
    check_redraw();
    open_menu(8, 0x40);
    point(0); // click on the club title, outside the popup
    require(press() == -1 && !c.u8(display), "Menu did not close");
    check_redraw();
    const auto resize = [&](GuiCanvas canvas) {
        const auto anchor = visible_club_player(c.s, display, history);
        const auto saved = setting(10);
        require(anchor && c.s.platform->resize_gui_canvas(c.s, canvas), "Squad viewport resize");
        build();
        restore_club_player(c.s, display, history, anchor);
        require(setting(10) == saved, "Resize wrote the club history");
        return anchor;
    };
    const auto row = offset();
    const auto left = player(row - row % 2), right = player(row);
    require(resize({800, 600}) == right && page.columns(table()) == 8 && offset() == row / 2 &&
                player(offset()) == left && c.u32(page.control(cell(offset(), 6)) + 0x48) == right,
            "Classic row did not contain the previous top player");
    require(resize({801, 900}) == left && player(offset()) == left, "Club list lost the classic first player");
    check_hits();
    require(resize({1280, 900}) == left && player(offset()) == left, "Width change jumped to another player");
    draw();
    page_down();
    const auto tail = offset();
    require(tail > 0 && tail + page.rows(table()) == total, "Last player unreachable");
    check_hits();
    const auto keeper = find([&](unsigned, int owner, unsigned action, unsigned value) {
        return owner >= 0 && page.columns(page.grid(owner)) == 20 && action == 10 && !value;
    });
    const auto target = player(tail);
    dispatch(keeper, int(cell(tail, 0)));
    const auto assigned = page.control(cell(tail, 0));
    require(offset() == tail && player(tail) == target && c.u32(assigned + 8) == 10 && !c.u32(assigned + 0x48),
            "Drop applied to a different player or lost the scroll position");
    const auto last = player(total - 1), link = cell(total - 1, 2);
    click(link);
    require(std::int32_t(invoke(0x10036f10, {link})) == -4, "Profile link did not navigate");
    const auto node = c.u32(c.toc(-0x7bb0) + 0x10);
    require(node != history && c.u32(c.u32(node)) == 0x10389ce0 && c.u32(node + 0x14) == last,
            "Wrong profile after scroll");
    std::cout << "Squad monitor: " << initial << " players, " << total
              << " with reserves, filters, popup commands, order, view parity, drag and last profile passed\n";
}

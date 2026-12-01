// The generic layout audit of the New Screens kit (docs/new-screens-framework.md, section 4). A screen declares which
// of its grids are the panel, its members and its button rows; the audit then checks, at any canvas, what every laid-out
// screen must satisfy: coverage (no control lost, hidden or re-aimed), everything inside the canvas and the panel, no
// overlapping controls, equal and well-placed buttons whose text bounds lie in their own cells, the primary button
// present, and that the layout ran or declined for the reason the scenario expects. Generic mutants (a button moved,
// narrowed, overlapped, hidden, swapped, left at classic bounds...) must be refused by the same audit. Needs TransferScene
// (adaptive_transfer_status_checks.hpp) and require_rejected (adaptive_paged_checks.hpp); included before the screen checks.
#include "ui_kit_screen.hpp"

struct ScreenAuditSpec {
    std::string name;
    int panel = -1;                 // the grid that holds the members (-1: none)
    std::vector<int> members;       // grids whose controls sit inside the panel
    std::vector<int> footers;       // grids that are button rows, in the original's order
    bool panel_centered = true;     // the panel is centered under the title bars
    std::string expected_decline;   // empty: the layout must have run
};

inline bool audit_visible(ScreenRect r) { return r.right > r.left && r.bottom > r.top; }
inline bool audit_overlap(ScreenRect a, ScreenRect b) { return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom; }

// The footer's buttons in column order, as (control index, rectangle).
inline std::vector<std::pair<unsigned, ScreenRect>> audit_buttons(TransferScene& t, int footer) {
    std::vector<std::tuple<unsigned, unsigned, ScreenRect>> found;
    for (unsigned i = 0; i < t.controls(); ++i) {
        if (t.c.i16(t.control(i) + 0x72) != footer) continue;
        const auto box = t.rect(t.control(i) + 0x10);
        if (audit_visible(box)) found.emplace_back(t.c.u32(t.control(i) + 0x20), i, box);
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return std::get<0>(a) < std::get<0>(b); });
    std::vector<std::pair<unsigned, ScreenRect>> result;
    for (const auto& [column, index, box] : found) result.emplace_back(index, box);
    return result;
}

inline void screen_audit(TransferScene& t, GuiCanvas size, const ScreenAuditSpec& spec, const std::vector<std::uint8_t>& old) {
    auto& c = t.c;
    const std::string name = spec.name;
    const auto fail = [&](const char* what) { throw std::runtime_error(name + ": " + what); };
    // 7. Ran, or declined on purpose.
    const auto decline = cm::aot::ui::last_decline();
    if (!spec.expected_decline.empty()) {
        if (std::string(decline.reason) != spec.expected_decline) fail("did not decline for the expected reason");
        return;
    }
    if (!decline.reason.empty()) throw std::runtime_error(name + ": the layout declined (" + std::string(decline.slot) + ": " + std::string(decline.reason) + ")");
    const ScreenRect canvas{0, 0, size.width, size.height};
    const ScreenRect safe{10, 10, size.width - 10, size.height - 10};
    const auto inside = [](ScreenRect a, ScreenRect b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; };
    ScreenRect panel = canvas;
    if (spec.panel >= 0) {
        panel = t.rect(t.grid(unsigned(spec.panel)));
        if (!inside(panel, safe)) fail("the panel is outside the canvas");
        if (spec.panel_centered) {
            const cm::aot::ScreenLayout shell{size};
            if (std::abs((panel.left + panel.right) - (shell.title().left + shell.title().right)) > 2) fail("the panel is not centered under the title bars");
        }
    }
    const auto is_member = [&](int owner) { return std::find(spec.members.begin(), spec.members.end(), owner) != spec.members.end(); };
    const auto is_footer = [&](int owner) { return std::find(spec.footers.begin(), spec.footers.end(), owner) != spec.footers.end(); };
    // 1. Coverage: nothing lost, re-aimed or hidden.
    if (c.u16(t.display + 0x129da6) != unsigned((old[0x129da6] << 8) | old[0x129da7])) fail("the control count changed");
    std::vector<unsigned> interactive;
    for (unsigned i = 0; i < t.controls(); ++i) {
        const auto at = t.control(i); const unsigned old_at = 0xba864 + i * 0x17c;
        if (c.u32(at + 8) != std::uint32_t(display_word(old, old_at + 8)) || c.u32(at + 0x48) != std::uint32_t(display_word(old, old_at + 0x48)) ||
            c.i16(at + 0x72) != int(std::int16_t(display_word(old, old_at + 0x70) & 0xffff)))
            fail("a control lost its action, payload or owner");
        const ScreenRect before{display_word(old, old_at + 0x10), display_word(old, old_at + 0x14), display_word(old, old_at + 0x18), display_word(old, old_at + 0x1c)};
        const auto box = t.rect(at + 0x10);
        const int owner = c.i16(at + 0x72);
        if (audit_visible(before) && !audit_visible(box)) fail("a visible control was hidden");
        if (!audit_visible(box)) continue;
        // 2. Inside.
        if (!inside(box, canvas)) fail("a control is outside the canvas");
        if (is_member(owner) && !inside(box, panel)) fail("a control is outside its panel");
        if (is_footer(owner) && !inside(box, safe)) fail("a footer control is outside the canvas margin");
        if (is_footer(owner) || (is_member(owner) && c.u32(at + 8))) interactive.push_back(i);
    }
    // 3. No overlaps between interactive controls.
    for (std::size_t a = 0; a < interactive.size(); ++a)
        for (std::size_t b = a + 1; b < interactive.size(); ++b)
            if (audit_overlap(t.rect(t.control(interactive[a]) + 0x10), t.rect(t.control(interactive[b]) + 0x10))) fail("interactive controls overlap");
    // 4. Button rows, and 6. the primary button.
    for (const int footer : spec.footers) {
        const auto grid = t.rect(t.grid(unsigned(footer)));
        const auto row = audit_buttons(t, footer);
        if (row.empty()) fail("a button row lost all its buttons");
        if (row.size() != c.u8(t.grid(unsigned(footer)) + 0xbb0)) fail("a button row lost a button");
        for (std::size_t k = 0; k < row.size(); ++k) {
            const auto& box = row[k].second;
            if (box.width() < cm::aot::ui::token::button_floor || box.width() > cm::aot::ui::token::button_max + 1) fail("a button is too narrow or too wide");
            if (std::abs(box.height() - cm::aot::ui::token::button_height) > 1) fail("a button has not the token height");
            if (std::abs(box.width() - row[0].second.width()) > 1) fail("buttons are unequal");
            if (box.top != row[0].second.top || box.bottom != row[0].second.bottom) fail("buttons are not on one line");
            if (k && (box.left < row[k - 1].second.right || box.left - row[k - 1].second.right > 2)) fail("buttons overlap, are out of order or apart");
            // The text is drawn inside the cell its button owns.
            const auto at = t.control(row[k].first);
            const int left = c.i32(at + 0x28), right = c.i32(at + 0x2c);
            if (left && right && (left < box.left || right > box.right)) fail("a button's text bounds lie outside its cell");
        }
        if (std::abs(row.front().second.left - grid.left) > 1 || std::abs(row.back().second.right - grid.right) > 1) fail("the buttons are not flush with their row");
        // The last button is the primary one: visible, inside the canvas and at the right end.
        if (!inside(row.back().second, safe) || row.back().second.right != grid.right) fail("the primary button is not at the row's right end");
    }
}

// Deterministic and refresh-stable: calling measure and publish again on every grid leaves the controls' bounds as they are.
inline std::vector<std::uint8_t> audit_boxes(TransferScene& t) {
    std::vector<std::uint8_t> out;
    for (unsigned k = 0; k < t.controls(); ++k) { const auto part = t.s.memory.copy_out(t.control(k) + 0x10, 16); out.insert(out.end(), part.begin(), part.end()); }
    return out;
}
inline void audit_refresh_stable(TransferScene& t, const std::string& name) {
    const auto before = audit_boxes(t);
    for (unsigned k = 0; k < t.grids(); ++k) { t.invoke(0x10714630, {t.grid(k)}); t.invoke(0x10714110, {t.grid(k), 0}); }
    require(audit_boxes(t) == before, (name + ": redraw lost the layout's control bounds").c_str());
}

// The canvases every screen is audited at: the six of the older checks, a width sweep from 800 to 2000 and a few
// real displays. The sweep is where a layout meant for the six goes wrong (an 801-1280 wide window).
inline std::vector<GuiCanvas> audit_canvases() {
    std::vector<GuiCanvas> sizes(transfer_canvases().begin(), transfer_canvases().end());
    for (const int height : {600, 770, 1035, 1500})
        for (int width = 800; width <= 2000; width += 40) sizes.push_back({width, height});
    for (const GuiCanvas extra : {GuiCanvas{1000, 770}, {1024, 768}, {1800, 1035}, {3200, 1800}, {1512, 982}}) sizes.push_back(extra);
    return sizes;
}

// Generic mutants of a laid-out display: each is applied, must be refused by `verify`, and is undone.
// `old` is the display before the layout (for the classic text bounds).
inline void audit_mutants(TransferScene& t, const ScreenAuditSpec& spec, const std::vector<std::uint8_t>& old,
                          const std::function<void()>& verify) {
    auto& c = t.c;
    const auto saved = t.s.memory.copy_out(t.display, 0x129da8);
    const auto restore = [&] { t.s.memory.copy_in(t.display, saved); };
    verify();
    for (const int footer : spec.footers) {
        const auto row = audit_buttons(t, footer);
        if (row.size() < 2) continue;
        const auto at = [&](std::size_t k) { return t.control(row[k].first); };
        const auto edit = [&](std::size_t k, int left, int right) { c.put32(at(k) + 0x10, left); c.put32(at(k) + 0x18, right); };
        {   // a button moved 5 px
            edit(1, row[1].second.left + 5, row[1].second.right + 5);
            require_rejected(verify, "a button moved 5 px"); restore();
        }
        {   // a button 10 px narrower
            edit(0, row[0].second.left, row[0].second.right - 10);
            require_rejected(verify, "a button 10 px narrower"); restore();
        }
        {   // two buttons overlapping
            edit(1, row[0].second.right - 20, row[1].second.right);
            require_rejected(verify, "two buttons overlapping"); restore();
        }
        {   // a button's right edge beyond the canvas
            const auto size_w = c.i32(t.grid(unsigned(footer)) + 8) + 1000;
            edit(row.size() - 1, row.back().second.left, size_w);
            require_rejected(verify, "a button beyond the canvas"); restore();
        }
        {   // the primary hidden
            c.put32(at(row.size() - 1) + 0x10, row.back().second.right);
            require_rejected(verify, "the primary hidden"); restore();
        }
        {   // the first and last buttons swapped
            const auto first = row.front().second, last = row.back().second;
            c.put32(at(0) + 0x10, last.left); c.put32(at(0) + 0x18, last.right);
            c.put32(at(row.size() - 1) + 0x10, first.left); c.put32(at(row.size() - 1) + 0x18, first.right);
            require_rejected(verify, "two buttons swapped"); restore();
        }
        {   // a button's text bounds back at the classic ones
            bool done = false;
            for (std::size_t k = 0; k < row.size() && !done; ++k) {
                const unsigned old_at = 0xba864 + row[k].first * 0x17c;
                const auto left = display_word(old, old_at + 0x28), right = display_word(old, old_at + 0x2c);
                if (!left || !right || (left >= row[k].second.left && right <= row[k].second.right)) continue;
                c.put32(at(k) + 0x28, left); c.put32(at(k) + 0x2c, right); done = true;
            }
            if (done) { require_rejected(verify, "a button's text bounds left at classic coordinates"); restore(); }
        }
    }
    {   // the panel left at its classic rectangle
        if (spec.panel >= 0) {
            const auto grid = t.grid(unsigned(spec.panel)); const unsigned old_at = 4 + unsigned(spec.panel) * 0xbf0;
            for (unsigned k = 0; k < 4; ++k) c.put32(grid + k * 4, display_word(old, old_at + k * 4));
            require_rejected(verify, "the panel left at classic coordinates"); restore();
        }
    }
    {   // an undeclared control hidden: the first member control that shows something
        for (unsigned k = 0; k < t.controls(); ++k) {
            const auto at = t.control(k);
            if (!audit_visible(t.rect(at + 0x10)) || std::find(spec.members.begin(), spec.members.end(), int(c.i16(at + 0x72))) == spec.members.end()) continue;
            c.put32(at + 0x10, c.i32(at + 0x18));
            require_rejected(verify, "an undeclared control hidden"); restore(); break;
        }
    }
    verify();
}

// The layout pass's own time (guest scan, binding, geometry and commit with AutoGrid's measure and publish): the median
// and the worst of `rounds` builds at each canvas. The builds themselves are not timed. Returns the largest median in
// microseconds; the budget of the proposal is 1 ms at 2000x1500, failed at four times that so noise cannot break it.
inline double audit_layout_time(TransferScene& t, const std::string& name, std::initializer_list<GuiCanvas> sizes, unsigned rounds = 50) {
    double worst_median = 0;
    const auto median_of = [](std::vector<double>& v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    for (const auto size : sizes) {
        std::vector<double> whole, kit, commit;
        for (unsigned i = 0; i < rounds; ++i) {
            t.rebuild(size);
            const auto begin = std::chrono::steady_clock::now();
            cm::aot::layout_built_screen(t.s, t.display, t.builder());
            whole.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count());
            const auto timing = cm::aot::ui::last_timing();
            kit.push_back(timing.kit_us); commit.push_back(timing.commit_us);
        }
        const double worst = *std::max_element(whole.begin(), whole.end());
        const double median = median_of(whole), kit_median = median_of(kit), commit_median = median_of(commit);
        std::cout << "layout time " << name << " " << size.width << "x" << size.height << ": median " << int(median) << " us = kit "
                  << int(kit_median) << " us (binding, geometry, validation) + commit " << int(commit_median)
                  << " us (writes, and AutoGrid's own measure/publish per grid); worst " << int(worst) << " us" << std::endl;
        // The kit's own part is held to four times 50 us; the commit is the original routines' time and is reported only.
        require(kit_median <= 200, (name + ": the kit's binding and geometry take more than four times their 50 us budget").c_str());
        worst_median = std::max(worst_median, median);
    }
    return worst_median;
}

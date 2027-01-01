#pragma once
#include "preferences.hpp"

namespace cm::aot::setup_start {
struct PreferenceEvents : Launch {
    using Launch::Launch;
    enum class Action { reset = 39, cancel, accept, language, currency, option, interval, video = 61 };
    static constexpr Word repaint = Word(-11), close = Word(-9);
    Word edit{}, mode{}, activeSlot{}, panels{}, page{};
    std::int16_t row{};

    Word panel(Word slot) const { return c.u32(panels + slot * 0x2c0); }
    Word event(Word view) const { return view + 0xc0000 + Word(row) * 0x17c; }

    // Each test of the original command chain reads the row again. Rows
    // without an action and the special index -1 use the manager fallback.
    bool selected(Action wanted) {
        const auto scratch = wanted == Action::interval ? 3u : 4u;
        auto code = row == -1 ? std::int16_t(0) : std::int16_t(c.u32(keep(scratch, event(page)) - 0x5794));
        record(Word(code));
        if (!code) {
            c.set(scratch, manager.base + 0x260000);
            code = c.i16(manager.fallback());
        }
        c.compare(0, code, int(wanted));
        return code == int(wanted);
    }
    Word value() {
        c.compare(0, row, -1);
        return row == -1 ? 0 : c.u32(event(page) - 0x5754);
    }
    Word apply(bool accept) {
        const auto back = accept ? 0x1033f994u : 0x1033f934u;
        invoke<0x1013feb0>(back, {accept ? edit : c.u32(c.toc(-0x7ac8))});
        // The editor is destroyed even if applying the chosen copy fails.
        c.set({{3, edit}, {4, 1}});
        owned<try_modern_game_config>(0x1013f4d0, back + 12);
        return close;
    }
    void changeLanguage() {
        invoke<0x1013fb60>(0x1033fa1c, {edit, Word(std::int8_t(value()))});
        c.compare_logical(0, mode, 0);
        if (mode) c.compare_logical(0, mode, 1);
        if (mode <= 1 && present(c.u32(load(3, -0x7b98)))) invoke<0x10343200>(0x1033fa40);
    }
    Word dispatch() {
        if (selected(Action::reset)) {
            c.set(3, edit);
            owned<try_modern_game_config>(0x1013f570, 0x1033f8dc);
        } else if (selected(Action::cancel)) return apply(false);
        else if (selected(Action::accept)) return apply(true);
        else if (selected(Action::language)) changeLanguage();
        else if (selected(Action::video)) {
            c.set({{3, edit}, {4, value()}});
            owned<try_modern_game_config>(0x101406f0, 0x1033fab8);
        } else if (selected(Action::currency)) {
            c.set({{3, edit}, {4, Word(std::int8_t(value()))}});
            owned<try_modern_game_config>(0x1013fc50, 0x1033fb34);
        } else if (selected(Action::option)) {
            invoke<0x1013f680>(0x1033fbac, {edit, value()});
        } else if (selected(Action::interval)) {
            invoke<0x1013f680>(0x1033fc04, {edit, 0x2000});
            // Selecting custom autosave can switch the active pane. Keep the
            // original manager but reload its current index and row value.
            page = panel(Word(c.i16(activeSlot)));
            c.set({{3, edit}, {4, Word(std::int16_t(value()))}});
            owned<try_modern_game_config>(0x1013fe00, 0x1033fc40);
        } else return 0;
        return repaint;
    }
    void run() {
        save<26>();
        manager.base = load(30, -0x7bb0);
        row = std::int16_t(keep(26, c.r(3)));
        c.set({{3, manager.base}, {4, 0}});
        push(0x50);
        edit = keep(27, invoke<0x1073ef70>(0x1033f864));
        const auto session = invoke<0x1073ef70>(0x1033f878, {manager.base, 1});
        activeSlot = keep(29, manager.base + 0x2c58);
        const auto slot = keep(4, Word(c.i16(activeSlot)));
        panels = keep(28, manager.base + 0x24);
        mode = keep(31, session & 255);
        page = keep(3, panel(slot));
        finish<26>(0x50, dispatch());
    }
};
inline void editPreferences(State& s, Port* port) {
    if (dispatch_debugging_option(s)) return;
    const auto action = settings_event(s);
    if (dispatch_new_screens_option(s, action) || dispatch_parallel_matches_option(s, action)) return;
    PreferenceEvents(s, 0x1033f840, port).run();
    const auto result = std::int32_t(s.r<4>(12));
    finish_new_screens_options(action, result);
    finish_parallel_matches_options(action, result);
}
} // namespace cm::aot::setup_start

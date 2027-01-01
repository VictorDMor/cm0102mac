#pragma once
#include "preference_frame.hpp"
#include "cash_adapter.hpp"
#include "database_adapter.hpp"
#include "font_cpp_adapter.hpp"

namespace cm::aot::setup_start {
struct PreferenceLists : PreferenceFrame {
    using PreferenceFrame::PreferenceFrame;
    Word choiceName() const { return local(0x8c); }
    bool readOnly() {
        c.compare_logical(0, mode, 3);
        return mode == 3;
    }
    void label(Word back, Word parent, Word line) {
        args({ink(-0x7b10), text});
        invoke<0x107445a0>(base + back, {manager.base, parent, 0, line, 1, 0, 1, 3});
    }
    void chosen(Word formattedBack, Word back, Word parent, Word line) {
        formatted(base + formattedBack, 0x26e, choiceName());
        args({c.u16(selected), text});
        invoke<0x107445a0>(base + back, {manager.base, parent, 1, line, 1, 0, 1, 2});
    }
    // A locked language or currency gets the same arrow cell without a
    // list. The font selector always creates its panel, even in mode 3.
    Word dropdown(Word parent, Word line, Word arrowBack, Word panelBack, Word lockedBack = 0) {
        if (lockedBack && readOnly()) {
            args({ink(-0x7bc8), 0});
            invoke<0x107445a0>(base + lockedBack, {manager.base, parent, 2, line, 48, c.u16(heading), 12, 1});
            return 0;
        }
        args({ink(-0x7bc8), 0, 0, 0});
        const Word arrow = invoke<0x107444e0>(base + arrowBack,
                                              {manager.base, parent, 2, line, 48, c.u16(heading), 12, 1});
        args({0, 0x100030});
        c.put32(local(0x40), c.u16(muted));
        c.put32(local(0x44), arrow);
        return panel(panelBack, {}, 0, 0, 0);
    }
    struct Choice {
        Word list, name, action, value;
        bool disabled = false;
        unsigned highlightRegister = 0;
    };
    void item(Word back, Choice choice, bool divider = false) {
        args({divider ? 0x1000010u : 0x10u});
        c.put32(local(0x3c), c.u16(muted));
        const Word highlight = c.u16(selected);
        if (choice.highlightRegister) c.set(choice.highlightRegister, highlight);
        c.put32(local(0x40), highlight);
        c.put32(local(0x44), choice.disabled ? 33 : 1);
        c.put32(local(0x48), 1);
        c.put32(local(0x4c), c.u16(heading));
        c.put32(local(0x50), choice.name);
        c.put32(local(0x54), 0);
        c.put32(local(0x58), choice.action);
        c.put32(local(0x5c), choice.value);
        c.put32(local(0x60), choice.list);
        c.set({{3, view()}, {4, divider ? 1u : 2u}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, base + back);
    }
    bool boundLanguage(Word index) {
        if (!index || !c.u32(c.toc(-0x7b98))) return true;
        c.set(3, index);
        owned<try_modern_database>(0x100b8b80, base + 0xd658);
        return flag(c.r(3));
    }
    void languageList() {
        if (languages < 2) return;
        caption(0xd4a0, 0x8ae);
        label(0xd4d4, selectors, 0);
        const Word menu = dropdown(selectors, 0, 0xd51c, 0xd568, 0xd5a8);
        if (mode != 3) keep(16, menu);
        // Recheck availability independently of the count used for layout.
        for (Word i = 0; i < 11; ++i) {
            if (!available(0xd5bc, keep(17, i))) continue;
            const Word name = c.u32(c.toc(-0x62c0) + 4 * i);
            invoke<0x1077dbf0>(base + 0xd5dc, {choiceName(), name});
            if (c.u8(edit + 8) == i) chosen(0xd600, 0xd630, selectors, 0);
            if (readOnly()) continue;
            const bool enabled = boundLanguage(i);
            keep(13, enabled ? 0 : choiceName());
            if (enabled) item(0xd6e0, {menu, choiceName(), 42, i});
            else item(0xd760, {menu, choiceName(), 0, 0, true});
        }
        row = keep(17, 1);
    }
    void currencyList() {
        caption(0xd784, 0x8b8);
        label(0xd7b8, selectors, row);
        const Word menu = dropdown(selectors, row, 0xd800, 0xd84c, 0xd88c);
        if (mode != 3) keep(15, menu);
        for (Word i = 0; i < 25; ++i) {
            keep(16, i);
            c.set({{3, choiceName()}, {4, 200}, {5, i}});
            owned<try_modern_cash>(0x1000b160, base + 0xd8a4);
            if (c.u8(edit + 9) == i) chosen(0xd8c8, 0xd8f8, selectors, row);
            if (!readOnly()) {
                keep(13, 0);
                item(0xd980, {menu, choiceName(), 43, i});
            }
        }
        keep(16, 25);
        c.compare(0, 25, 25);
    }
    void fontList() {
        const Word line = row + 1;
        c.set(5, pool + 0x130);
        caption(0xd9a0, 0x8c2);
        label(0xd9d4, selectors, line);
        const Word menu = keep(16, dropdown(selectors, line, 0xda14, 0xda60));
        c.set(3, edit);
        owned<try_modern_game_config>(0x101406e0, base + 0xda6c);
        c.set({{4, text}, {5, 2000}});
        owned<try_modern_font_cpp>(0x10750b60, base + 0xda78);
        const Word highlight = c.u16(selected);
        args({highlight, text});
        invoke<0x107445a0>(base + 0xdaa4, {manager.base, selectors, 1, line, 1, highlight, 1, 2});
        if (readOnly()) return;
        for (Word i = 0; i < 2; ++i) {
            c.set(5, pool + 0x130);
            caption(i ? 0xdb44 : 0xdabc, i ? 0x909 : 0x8e7);
            item(i ? 0xdbbc : 0xdb34, {menu, text, 61, Word(-1) - i, false, 13});
        }
        owned<try_modern_font_cpp>(0x10750b00, base + 0xdbc0);
        const auto count = std::min(20, int(c.r(3)));
        keep(15, Word(count));
        c.compare(0, count, 0);
        if (count <= 0) return;
        item(0xdc4c, {menu, 0, 0, 0}, true);
        keep(13, choiceName());
        for (int i = 0; i < count; ++i) {
            keep(24, Word(i));
            c.set({{3, Word(i)}, {4, choiceName()}, {5, 200}});
            owned<try_modern_font_cpp>(0x10750b60, base + 0xdc68);
            item(0xdce0, {menu, choiceName(), 61, Word(i)});
        }
        keep(24, Word(count));
        c.compare(0, count, count);
    }
    void lists() {
        frame();
        message = text;
        languageList();
        currencyList();
        fontList();
        grid = keep(13, gridPanel(0xdd50, optionWidths));
    }
};
} // namespace cm::aot::setup_start

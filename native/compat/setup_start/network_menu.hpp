#pragma once
#include "manager_dialog.hpp"

namespace cm::aot::setup_start {
struct NetworkScreen : ManagerDialog {
    using ManagerDialog::ManagerDialog;
    Word nameBuffer{};
    Word session() const { return c.u32(manager.base + 0x2c64); }
    Word display() const { return c.u32(current() + 0x24); }
    void connect(Word back) {
        invoke<0x1073f450>(back, {manager.base, c.toc(-0x63d4), c.toc(-0x63d8)});
    }
    void heading(Word back, unsigned bannerReg, unsigned colourReg, Word label, bool loadPool = false) {
        invoke<0x10712d00>(back);
        const auto banner = keep(bannerReg, invoke<0x10355cf0>(back + 4));
        const auto colour = keep(colourReg, invoke<0x10355d30>(back + 16, {1}));
        const auto normal = invoke<0x10355d30>(back + 28, {0});
        invoke<0x10744250>(back + 48, {manager.base, normal, colour, banner});
        invoke<0x102a1070>(back + 60, {4, 0});
        if (loadPool) {
            pool = c.toc(-0x4e18);
            back += 4;
        }
        invoke<0x10727890>(back + 72, {message, pool + label});
        invoke<0x107442f0>(back + 84, {manager.base, message});
    }
    void navigation(Word back, Word next) {
        const auto disableBack = !std::int8_t(invoke<0x1073eb00>(back, {manager.base, 0}));
        c.set({{3, Word(disableBack)}, {4, next}});
        owned<try_modern_gui_utils>(0x1074b0a0, back + 24);
    }
    // Selection and editing both use a 50-byte name buffer. Re-read
    // it after adding the editor, which may have filled it in.
    void nameNavigation(unsigned saved, Word back) {
        const auto size = invoke<0x1077dbd0>(back, {nameBuffer});
        navigation(back + 24, keep(saved, size != 0));
    }
    struct Selection {
        int action;
        Word source;
    };
    Selection selection(Word input, Word table) {
        const auto index = std::int16_t(input);
        const Word row = table + 0xc0000 + Word(index) * 0x17c;
        if (index != -1) {
            if (const auto id = std::int16_t(c.u32(row - 0x5794))) return {id, row};
        }
        return {c.i16(manager.fallback()), manager.base + 0x260000};
    }
    Word generic(Word event, Word back) {
        const auto menu = invoke<0x102a54b0>(back, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(back + 20, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};

struct NetworkMenu : NetworkScreen {
    using NetworkScreen::NetworkScreen;
    void open() {
        save<32>();
        manager.base = load(3, -0x7bb0);
        push(0x40);
        flag(invoke<0x1073e4b0>(0x10337878, {manager.base, c.toc(-0x4e58), c.toc(-0x4e5c), 0, 0, 0}));
        finish<32>(0x40, c.r(3));
    }
    void build() {
        save<27>();
        c.set(3, Word(-1));
        message = load(27, -0x7bb8);
        manager.base = load(28, -0x7bb0);
        pool = load(29, -0x4e18);
        push(0x3b0);
        const auto options = c.sp() + 0x48;
        constexpr Word labels[] = {0x2ae, 0x2c1, 0x2da, 0x2ef};
        for (Word i = 0; i < std::size(labels); ++i) {
            c.put16(options + i * 0xd4, 0xffff);
            c.put16(options + i * 0xd4 + 2, 0);
        }
        heading(0x103378d8, 30, 31, 0x8e);
        for (Word i = 0; i < std::size(labels); ++i) {
            const auto item = options + i * 0xd4;
            invoke<0x10727890>(0x10337938 + i * 20, {item + 4, pool + labels[i]});
            c.put32(item + 0xcc, 16 + i);
        }
        extra({options, 0, 0});
        c.set({{3, 110}, {4, 145}, {5, 780}, {6, 535}, {7, 2}, {8, 6}, {9, 3}, {10, 4}});
        owned<try_modern_gui_utils>(0x1074a650, 0x103379b4);
        navigation(0x103379c0, 0);
        finish<27>(0x3b0, c.r(3));
    }
    Word event() {
        save<32>();
        spill(31);
        manager.base = load(4, -0x7bb0);
        const auto input = keep(31, c.r(3));
        push(0x40);
        const auto table = keep(3, display());
        const auto [action, source] = selection(input, table);
        keep(5, source);
        if (action >= 16 && action <= 18) {
            // New, quick start and load carry two signed byte options.
            c.compare(0, action, action);
            invoke<0x10337c00>(0x10337a68 + Word(action - 16) * 0x58, {action != 16, action == 17});
            return handled;
        }
        c.compare(0, action, 19);
        if (action == 19) {
            invoke<0x10338300>(0x10337b68);
            return handled;
        }
        c.compare(0, action, -3);
        return action == -3 ? 0 : generic(input, 0x10337bc4);
    }
};
inline void openNetworkMenu(State& s, Port* port) { NetworkMenu(s, 0x10337850, port).open(); }
inline void buildNetworkMenu(State& s, Port* port) { NetworkMenu(s, 0x10337890, port).build(); }
inline void handleNetworkMenu(State& s, Port* port) {
    NetworkMenu call(s, 0x103379f0, port);
    call.restore<31>(0x40, call.event());
}
} // namespace cm::aot::setup_start

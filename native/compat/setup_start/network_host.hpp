#pragma once
#include "network_menu.hpp"
#include "utils_adapter.hpp"
#include <optional>

namespace cm::aot::setup_start {
struct HostName : NetworkScreen {
    using NetworkScreen::NetworkScreen;

    void open() {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        spill(30);
        const auto quickStart = keep(30, c.r(4));
        spill(29);
        const auto fromFile = keep(29, c.r(3));
        push(0x50);
        if (flag(invoke<0x1073e4b0>(0x10337c40, {manager.base, c.toc(-0x4e60), c.toc(-0x4e64), 0, 0, 0}))) {
            history(0, Word(std::int8_t(fromFile)), 0x10337c5c);
            history(1, Word(std::int8_t(quickStart)), 0x10337c70);
            c.put8(load(3, -0x4e1c), 0);
        }
        restore<29>(0x50);
    }
    void build() {
        save<27>();
        manager.base = load(30, -0x7bb0);
        c.set(5, 0);
        const auto loaded = load(4, -0x62ac);
        const auto redirect = load(3, -0x62b0);
        message = load(27, -0x7bb8);
        nameBuffer = load(31, -0x4e1c);
        push(0x80);
        const auto existing = session();
        c.put8(loaded, 0);
        c.put8(redirect, 0);
        if (!present(existing)) connect(0x10337cec);
        heading(0x10337cf0, 29, 28, 0x301, true);
        keep(28, 0);
        keep(29, 4);
        extra({34, c.u16(c.toc(-0x7bdc)), 0, 12, 4, c.u16(c.toc(-0x7bc8)), nameBuffer, 50, 20, 0, Word(-1)});
        c.set({{3, display()}, {4, 24}, {5, 150}, {6, 310}, {7, 740}, {8, 370}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, 0x10337dd0);
        nameNavigation(27, 0x10337dd8);
        finish<27>(0x80, c.r(3));
    }
};
inline void openHostName(State& s, Port* port) { HostName(s, 0x10337c00, port).open(); }
inline void buildHostName(State& s, Port* port) { HostName(s, 0x10337ca0, port).build(); }

struct HostCommands : NetworkScreen {
    using NetworkScreen::NetworkScreen;
    Word redirect{}, directory{};

    void browser(bool quickStart) {
        c.set({{3, pool + 2}, {4, pool + 0x130}});
        owned<try_modern_utils>(0x10746280, 0x10338150);
        invoke<0x1077dbf0>(0x1033815c, {directory, c.r(3)});
        if (quickStart) {
            showBrowser(FileAction::quick, directory, 0, 0x1033816c, c.sp() + 0x78, 0x2c1, BrowserOrigin::host);
        } else {
            const auto config = keep(23, c.u32(preferences));
            const auto filename = keep(22, config + 0x10c);
            showBrowser(FileAction::saved, config + 12, filename, 0x103381f0, c.sp() + 0x78, 0x2da, BrowserOrigin::host);
        }
    }
    std::optional<Word> loadFile(Word file, FileAction action) {
        choose(file, action, 0x10337ef4);
        if (!flag(invoke<0x10346bc0>(0x10337f08, {file}))) {
            freePath(file, 0x10337f18);
            if (flag(c.u8(load(3, -0x63cc)))) {
                const bool fast = flag(c.u8(quick));
                invoke<0x10340d40>(fast ? 0x10337f3c : 0x10337f48, {!fast});
                return handled;
            }
            if (flag(c.u8(load(3, -0x63d0)))) {
                const bool fast = flag(c.u8(quick));
                invoke<0x103410b0>(fast ? 0x10337f74 : 0x10337f80, {!fast});
                return handled;
            }
            compat::source_alert(*this, pool, message, {0x8da, 0x58, 0x50, 0x10337fa0}, {13, 23, 36});
            const auto running = c.toc(-0x7bac);
            c.put8(running, 0);
            invoke<0x1076f7d0>(0x10337fe4, {Word(-1), running});
        }
        freePath(file, 0x10337fec);
        invoke<0x1013feb0>(0x10337ff4, {c.u32(preferences)});
        const auto count = invoke<0x103556e0>(0x10337ffc, {0});
        c.compare(0, std::int32_t(count), 0);
        if (!count) {
            const auto result = invoke<0x10354fe0>(0x10338010, {0, nameBuffer});
            c.compare(0, std::int32_t(result), 0);
            if (result) return result;
            invoke<0x10338a90>(0x10338020);
            invoke<0x10339920>(0x10338024);
            return handled;
        }
        const auto prompt = keep(19, invoke<0x10354eb0>(0x10338030));
        const auto result = invoke<0x10354fe0>(0x10338040, {0, nameBuffer});
        c.compare(0, std::int32_t(result), 0);
        if (result) return result;
        if (!flag(prompt)) return std::nullopt;
        invoke<0x10338a90>(0x10338058);
        return handled;
    }
    std::optional<Word> pending() {
        if (!flag(c.u8(manager.base + 0x2c5f))) return std::nullopt;
        const auto action = FileAction(keep(18, c.u32(manager.action())));
        keep(4, manager.action());
        if (action != FileAction::quick && action != FileAction::saved) return std::nullopt;
        const auto config = c.u32(preferences);
        c.put32(manager.action(), 0);
        invoke<0x1013feb0>(0x10337eac, {config});
        const auto slot = keep(22, manager.path());
        const auto file = keep(19, c.u32(slot));
        if (present(file)) {
            c.put32(slot, 0);
            if (const auto result = loadFile(file, action)) return result;
        }
        c.put32(slot, 0);
        return std::nullopt;
    }
    Word run() {
        save<18>();
        manager.base = load(25, -0x7bb0);
        const auto input = keep(31, c.r(3));
        directory = load(23, -0x4e34);
        preferences = load(24, -0x7ac8);
        redirect = load(26, -0x62b0);
        quick = load(27, -0x743c);
        nameBuffer = load(28, -0x4e1c);
        message = load(29, -0x7ba8);
        pool = load(30, -0x4e18);
        push(0x240);
        const auto fromFile = keep(21, Word(std::int8_t(invoke<0x1073ef70>(0x10337e60, {manager.base, 0}))));
        const auto quickStart = keep(20, Word(std::int8_t(invoke<0x1073ef70>(0x10337e70, {manager.base, 1}))));
        if (const auto result = pending()) return *result;
        const auto [action, source] = selection(input, display());
        keep(4, source);
        c.compare(0, action, 20);
        if (action == 20) return Word(-11);
        c.compare(0, action, -3);
        if (action == -3) {
            if (!present(invoke<0x1077dbd0>(0x10338110, {nameBuffer}))) return Word(-11);
            c.put8(redirect, 1);
            if (flag(fromFile)) browser(quickStart);
            else invoke<0x10335330>(0x10338134);
            return handled;
        }
        c.compare(0, action, -2);
        if (action == -2) invoke<0x1073f4e0>(0x103382b4, {manager.base});
        return generic(input, 0x103382bc);
    }
};
inline void handleHostName(State& s, Port* port) {
    HostCommands call(s, 0x10337e20, port);
    call.finish<18>(0x240, call.run());
}
} // namespace cm::aot::setup_start

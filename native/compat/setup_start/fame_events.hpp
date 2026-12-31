#pragma once
#include "launch.hpp"
#include "hall_of_fame_adapter.hpp"

namespace cm::aot::setup_start {
inline void openHallOfFame(State& s, Port* port) {
    Launch call(s, 0x1033fc60, port);
    call.save<32>();
    call.spill(31);
    const auto manager = call.manager.base = call.load(31, -0x7bb0);
    call.push(0x40);
    if (call.flag(call.invoke<0x1073e4b0>(0x1033fc90, {manager, call.c.toc(-0x4ec8), call.c.toc(-0x4ecc), 0, 0, 0})))
        for (Word i = 0; i < 3; ++i) call.history(i, 0, 0x1033fcac + i * 20);
    call.restore<31>(0x40);
}

struct FameEvents : Launch {
    using Launch::Launch;
    Word table{}, running{};

    // Action 40 writes a text report. Action 41 merges the selected file
    // into the ranking and then writes the game's own Hall of Fame table.
    void fileResult(bool importing) {
        const auto path = keep(22, manager.path());
        c.put32(manager.action(), 0);
        const auto file = keep(20, c.u32(path));
        if (present(file)) {
            c.put32(path, 0);
            c.set({{3, c.u32(table)}, {4, file}});
            if (importing) {
                c.set(5, 0);
                owned<try_modern_hall_of_fame>(0x10141500, 0x103409f4);
            } else {
                owned<try_modern_hall_of_fame>(0x10141ca0, 0x10340950);
            }
            if (!flag(c.r(3))) {
                // The original releases the name before the assertion and
                // again below if the dialog returns.
                freePath(file, importing ? 0x10340a04 : 0x10340960);
                alert(importing ? compat::AlertSite{5353, 0x60, 0x50, 0x10340a1c}
                                : compat::AlertSite{5324, 0x80, 0x58, 0x10340978}, running);
            }
            if (importing) {
                c.set(3, c.u32(table));
                owned<try_modern_hall_of_fame>(0x10141990, 0x10340a5c);
            }
            freePath(file, importing ? 0x10340a64 : 0x103409b8);
        }
        c.put32(path, 0);
    }
    Word browser(bool importing) {
        const auto folder = keep(27, keep(4, c.u32(preferences)) + 12);
        const auto back = importing ? 0x10340c80u : 0x10340bb8u;
        const auto x = keep(26, Word(std::int16_t(invoke<0x10355d30>(back, {0}))));
        const auto y = keep(25, Word(std::int16_t(invoke<0x10355d30>(back + 12, {1}))));
        const auto buffer = c.sp() + (importing ? 0xa0 : 0x230);
        const auto title = keep(24, invoke<0x10727890>(back + 28, {buffer, pool + (importing ? 0x131 : 0xc8a)}));
        invoke<0x10727890>(back + 44, {buffer + 0xc8, pool + (importing ? 0xcb0 : 0xc78)});
        c.put32(c.sp() + 0x38, x);
        c.put32(c.sp() + 0x3c, importing ? 41 : 40);
        for (Word at = 0x40; at <= 0x4c; at += 4) c.put32(c.sp() + at, 0);
        c.set({{4, title}, {5, !importing}, {6, folder}, {7, pool + (importing ? 0xcc3 : 0xc9a)},
               {8, pool + (importing ? 0x130 : 0xc9f)}, {9, importing ? c.toc(-0x62c4) : 0}, {10, y}});
        owned<try_modern_file_screens>(0x100edf20, importing ? 0x10340cec : 0x10340c24);
        return handled;
    }
    Word event() {
        save<20>();
        manager.base = load(28, -0x7bb0);
        const auto input = keep(24, c.r(3));
        table = load(26, -0x7414);
        preferences = load(27, -0x7ac8);
        running = load(29, -0x7bac);
        message = load(30, -0x7ba8);
        pool = load(31, -0x4e18);
        push(0x3f0);

        const auto category = std::int8_t(invoke<0x1073ef70>(0x10340908, {manager.base, 0}));
        keep(25, Word(category));
        if (flag(c.u8(manager.base + 0x2c5f))) {
            const auto pending = keep(21, c.u32(keep(23, manager.action())));
            if (pending == 40 || pending == 41) fileResult(pending == 41);
        }
        const auto index = std::int16_t(input);
        if (index != -1) {
            const auto panel = std::int16_t(invoke<0x1073ef70>(0x10340a84, {manager.base, 2}));
            history(1, invoke<0x10743510>(0x10340a90, {manager.base, Word(panel)}), 0x10340aa4);
        }
        const auto group = manager.base + Word(c.i16(manager.base + 0x2c58)) * 0x2c0;
        const auto row = c.u32(group + 0x24) + 0xc0000 + Word(index) * 0x17c;
        const auto command = index == -1 ? 0 : std::int16_t(c.u32(row - 0x5794));
        const auto action = command ? command : c.i16(manager.fallback());
        keep(4, command ? row : manager.base + 0x260000);
        if (action == 46) {
            const auto choice = index == -1 ? 0 : c.u32(row - 0x5754);
            c.compare(0, category, std::int8_t(choice));
            if (category != std::int8_t(choice)) {
                history(0, choice, 0x10340b5c);
                return Word(-11);
            }
        }
        if (action == 47 || action == 48) return browser(action == 48);
        const auto menu = invoke<0x102a54b0>(0x10340cfc, {input});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x10340d10, {input});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void handleHallOfFame(State& s, Port* port) {
    FameEvents call(s, 0x103408d0, port);
    call.finish<20>(0x3f0, call.event());
}
} // namespace cm::aot::setup_start

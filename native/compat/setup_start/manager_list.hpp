#pragma once
#include "manager_dialog.hpp"
#include "manager_slots.hpp"
#include "graph_carbon_adapter.hpp"

namespace cm::aot::setup_start {
struct ManagerMenu : ManagerDialog {
    using ManagerDialog::ManagerDialog;

    void open() {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        push(0x40);
        if (flag(invoke<0x1073e4b0>(0x10338ac0, {manager.base, c.toc(-0x4e20), c.toc(-0x4e24), 0, 0, 0}))) {
            for (Word i = 0; i < 5; ++i)
                history(i, 0, 0x10338adc + i * 20);
        }
        restore<31>(0x40);
    }

    // Keep the five observations interleaved with their history calls.
    // A change invalidates the old screen before its command is read.
    Word inactive(Word back) {
        return Word(std::int16_t(invoke<0x1073ff80>(back, {manager.base})));
    }
    void remember() {
        history(0, invoke<0x103556e0>(0x103395f4, {0}), 0x10339608);
        history(1, inactive(0x10339610), 0x10339624);
        history(2, c.u32(c.u32(humans) + 8), 0x1033963c);
        history(3, invoke<0x103556e0>(0x10339644, {1}), 0x10339658);
        history(4, c.u32(c.u32(humans) + 12), 0x10339670);
    }
    bool unchanged(Word slot, Word value, Word back) {
        keep(28, value);
        const auto old = invoke<0x1073ef70>(back, {manager.base, slot});
        c.compare(0, std::int32_t(old), std::int32_t(value));
        return old == value;
    }
    bool upToDate() {
        return unchanged(0, invoke<0x103556e0>(0x103396c0, {0}), 0x103396d0) &&
               unchanged(1, inactive(0x103396e8), 0x103396f8) &&
               unchanged(2, c.u32(keep(5, c.u32(humans)) + 8), 0x1033971c) &&
               unchanged(3, invoke<0x103556e0>(0x10339734, {1}), 0x10339744) &&
               unchanged(4, c.u32(keep(5, c.u32(humans)) + 12), 0x10339768);
    }
    Word event() {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        spill(30);
        humans = load(30, -0x7a54);
        spill(29);
        const auto input = keep(29, c.r(3));
        spill(28);
        push(0x50);
        if (!upToDate()) return Word(-11);

        const auto index = std::int16_t(input);
        const auto display = c.u32(current() + 0x24);
        const auto row = display + 0xc0000 + Word(index) * 0x17c;
        const auto command = index == -1 ? 0 : std::int16_t(c.u32(row - 0x5794));
        const auto action = command ? command : c.i16(manager.fallback());
        const auto source = command ? row : manager.base + 0x260000;
        keep(4, source);
        c.compare(0, action, 24);
        if (action == 24) {
            const auto staff = keep(28, index == -1 ? 0 : c.u32(row - 0x5754));
            if (hasPassword(0x103397fc, staff))
                invoke<0x1033c2a0>(0x10339810, {staff});
            else
                invoke<0x1033c900>(0x10339820, {staff});
            return handled;
        }
        if (!flag(c.u8(load(4, -0x745c)))) {
            keep(4, source);
            c.compare(0, action, -2);
            if (action == -2) return 0;
            c.compare(0, action, 25);
            if (action == 25) return leave;
        }
        const auto menu = invoke<0x102a54b0>(0x103398d8, {input});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x103398ec, {input});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void openManagerList(State& s, Port* port) {
    ManagerMenu(s, 0x10338a90, port).open();
}
inline void handleManagerList(State& s, Port* port) {
    ManagerMenu call(s, 0x10339690, port);
    call.restore<28>(0x50, call.event());
}
} // namespace cm::aot::setup_start

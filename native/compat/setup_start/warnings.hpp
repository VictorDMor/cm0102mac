#pragma once
#include "manager_dialog.hpp"
#include <algorithm>

namespace cm::aot::setup_start {
template <bool Memory> struct SetupWarning : ManagerDialog {
    using ManagerDialog::ManagerDialog;
    static constexpr Word first = Memory ? 0x103410b0 : 0x10340d40;
    static constexpr Word dismiss = Memory ? 52 : 51;
    void open() {
        save<32>();
        spill(31);
        const auto career = load(6, -0x745c);
        spill(30);
        const auto mode = keep(30, c.r(3));
        manager.base = load(31, -0x7bb0);
        push(0x40);
        if (flag(invoke<0x1073e4b0>(first + 0x3c,
                 {manager.base, c.toc(Memory ? -0x4edc : -0x4ed4), c.toc(Memory ? -0x4ee0 : -0x4ed8),
                  c.u8(career), 0, 0})))
            history(0, std::uint8_t(mode), first + 0x58);
        restore<30>(0x40);
    }
    // Text has four variants. Only the exact values 2 and 3 enable
    // the additional quit command on the memory warning.
    void body(Word mode) {
        if constexpr (Memory) {
            if (mode == 2 || mode == 3) {
                invoke<0x10727890>(0x103411c8, {message, pool + 0xebc});
                extra({1, c.u16(ink), message, 61, 0});
                invoke<0x10744430>(0x10341210, {manager.base, 375, 510, 505, 530, 48, c.u16(style), 12});
            }
            constexpr Word labels[] = {0xed0, 0xf45, 0xfbb, 0x102e};
            constexpr Word backs[] = {0x10341224, 0x1034123c, 0x10341254, 0x10341264};
            const auto choice = std::min(mode, 3u);
            invoke<0x10727890>(backs[choice], {message, pool + labels[choice]});
        } else {
            const auto detail = c.sp() + 0x68;
            const auto value = invoke<0x10739680>(0x10340e3c);
            auto& s = c.s;
            c.set({{3, detail}, {4, pool + 0xcd2}, {5, value}});
            service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
                0x10340e4c, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
            constexpr Word labels[] = {0xcd5, 0xd4c, 0xdc4, 0xe39};
            constexpr Word backs[] = {0x10340e64, 0x10340e80, 0x10340e9c, 0x10340eb0};
            const auto choice = std::min(mode, 3u);
            invoke<0x10727890>(backs[choice], {message, pool + labels[choice], detail});
        }
    }
    void build() {
        constexpr auto frame = Memory ? 0x90 : 0xb0;
        constexpr auto saved = Memory ? 24 : 25;
        save<saved>();
        manager.base = load(31, -0x7bb0);
        ink = load(29, -0x7bc8);
        if constexpr (Memory) style = load(24, -0x7bc4);
        message = load(30, -0x7bb8);
        pool = load(25, -0x4e18);
        push(frame);
        const auto base = Memory ? 0x10341150u : 0x10340ddcu;
        const auto mode = keep(26, std::uint8_t(invoke<0x1073ef70>(base, {manager.base, 0})));
        invoke<0x10712d00>(base + 8);
        invoke<0x102a1070>(base + 20, {4, 0});
        const auto banner = keep(27, invoke<0x10355cf0>(base + 24));
        const auto bright = keep(28, invoke<0x10355d30>(base + 36, {1}));
        const auto normal = invoke<0x10355d30>(base + 48, {0});
        invoke<0x10744250>(base + 68, {manager.base, normal, bright, banner});
        invoke<0x10727890>(base + 80, {message, pool + (Memory ? 0xeb2 : 0xcc8)});
        invoke<0x107442f0>(base + 92, {manager.base, message});
        body(mode);
        prompt(Memory ? 0x1034129c : 0x10340ee8);
        invoke<0x10727890>(Memory ? 0x103412a8 : 0x10340ef4, {message, pool + 0x785});
        if constexpr (!Memory) {
            style = c.toc(-0x7bc4);
            keep(28, 12);
        }
        const auto color = c.u16(style);
        extra({48, color, color, 12, 4, c.u16(ink), message, 0, dismiss, 0, Word(-1)});
        c.set({{3, c.u32(current() + 0x24)}, {4, 2}, {5, 100}, {6, 555}, {7, 790}, {8, 590}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, Memory ? 0x10341324 : 0x10340f74);
        finish<saved>(frame, c.r(3));
    }
    int action(Word screen, Word input) {
        const auto index = std::int16_t(input);
        const auto row = screen + Word(index) * 0x17c;
        const auto command = index == -1 ? 0 : std::int16_t(c.u32(row + 0xba86c));
        return command ? command : c.i16(manager.fallback());
    }
    Word event() {
        save<32>();
        spill(31);
        manager.base = load(Memory ? 31 : 4, -0x7bb0);
        if constexpr (Memory) {
            spill(30);
            keep(30, manager.base + 0x2c58);
            spill(29);
            keep(29, manager.base + 0x24);
            spill(28);
        }
        const auto input = keep(Memory ? 28 : 31, c.r(3));
        push(Memory ? 0x50 : 0x40);
        const auto screen = keep(Memory ? 4 : 5, c.u32(current() + 0x24));
        auto command = action(screen, input);
        if (command == int(dismiss)) {
            c.set(3, manager.base);
            owned<try_modern_screen_manager>(0x1073ec00, Memory ? 0x103413c4 : 0x10341004);
            return flag(c.r(3)) ? Word(-9) : leave;
        }
        if constexpr (Memory) {
            if (command == 61) invoke<0x1076f7d0>(0x10341424, {0});
            // A returning quit service can have changed the active group.
            command = action(c.u32(current() + 0x24), input);
        }
        c.compare(0, command, -2);
        if (command == -2) return 0;
        const auto menu = invoke<0x102a54b0>(Memory ? 0x10341484 : 0x1034106c, {input});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(Memory ? 0x10341498 : 0x10341080, {input});
        carry(result | (0 - result), 31);
        return result;
    }
    void handle() { restore<Memory ? 28 : 31>(Memory ? 0x50 : 0x40, event()); }
};
inline void openDiskWarning(State& s, Port* port) { SetupWarning<false>(s, 0x10340d40, port).open(); }
inline void buildDiskWarning(State& s, Port* port) { SetupWarning<false>(s, 0x10340db0, port).build(); }
inline void handleDiskWarning(State& s, Port* port) { SetupWarning<false>(s, 0x10340f90, port).handle(); }
inline void openMemoryWarning(State& s, Port* port) { SetupWarning<true>(s, 0x103410b0, port).open(); }
inline void buildMemoryWarning(State& s, Port* port) { SetupWarning<true>(s, 0x10341120, port).build(); }
inline void handleMemoryWarning(State& s, Port* port) { SetupWarning<true>(s, 0x10341340, port).handle(); }
} // namespace cm::aot::setup_start

#pragma once
#include "manager_list.hpp"

namespace cm::aot::setup_start {
struct ManagerRows : ManagerMenu {
    using ManagerMenu::ManagerMenu;
    ManagerSlots slots;
    Word highlight{}, inGame{}, panel{}, row{}, staff{};
    bool allowContinue = true;

    Word heading() {
        invoke<0x10712d00>(0x10338b88);
        const auto banner = keep(18, invoke<0x10355cf0>(0x10338b8c));
        const auto bright = keep(17, invoke<0x10355d30>(0x10338b98, {1}));
        const auto normal = invoke<0x10355d30>(0x10338ba4, {0});
        invoke<0x10744250>(0x10338bb8, {manager.base, normal, bright, banner});
        invoke<0x102a1070>(0x10338bc4, {4, 0});
        invoke<0x10727890>(0x10338bd0, {message, pool + 0x350});
        invoke<0x107442f0>(0x10338bdc, {manager.base, message});

        keep(17, 145);
        if (!present(c.u32(manager.base + 0x2c64))) return 145;
        const auto names = c.sp() + 0x2c4;
        const auto count = std::int32_t(keep(18, invoke<0x1073c700>(0x10338bf8, {manager.base, names})));
        record(Word(count));
        if (!count) return 145;
        keep(15, 0);
        keep(17, 0);
        for (int i = 0; i < count; ++i) {
            const auto name = names + Word(i) * 20;
            if (i == 0) {
                invoke<0x10727890>(0x10338c28, {message, pool + 0x35f, name});
            } else {
                invoke<0x1077dc60>(0x10338c38, {message, pool + 0x382});
                invoke<0x1077dc60>(0x10338c48, {message, name});
            }
            keep(17, Word(i + 1) * 20);
            keep(15, i + 1);
        }
        c.set({{3, 2}, {4, message}});
        owned<try_modern_graph_carbon>(0x1076d1e0, 0x10338c64);
        extra({2, c.u16(highlight), message});
        invoke<0x10744390>(0x10338ca0, {manager.base, 110, 145, c.r(3) + 126, 165, 2, 0, 12});
        return keep(17, 170);
    }
    void label(Word column, Word colour, Word back) {
        extra({c.u16(colour), message});
        invoke<0x107445a0>(back, {manager.base, panel, column, row, 1, 0, 1, 3});
    }
    void formatted(Word back, Word format, Word first, Word second = 0) {
        c.set({{3, message}, {4, pool + format}, {5, first}});
        if (second) c.set(6, second);
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void clubName(Word club, Word out, Word size, Word back) {
        c.set({{3, club}, {4, 0}, {5, out}, {6, size}, {7, 1}, {8, 1}});
        owned<try_modern_database>(0x100d0940, back);
    }
    void details() {
        const auto name = c.sp() + 0x1fc;
        c.set({{3, staff}, {4, name}, {5, 200}, {6, 1}});
        owned<try_modern_database>(0x100caeb0, 0x10338dbc);
        formatted(0x10338dcc, 0x26e, name);
        label(0, highlight, 0x10338dfc);

        const auto national = c.u32(staff + 0x20);
        if (present(national) && present(c.u32(staff + 0x24))) {
            clubName(national, c.sp() + 0x134, 200, 0x10338e2c);
            clubName(c.u32(staff + 0x24), c.sp() + 0x6c, 200, 0x10338e48);
            formatted(0x10338e5c, 0x468, c.sp() + 0x134, c.sp() + 0x6c);
            label(1, ink, 0x10338e8c);
        } else if (national) {
            clubName(national, message, 2000, 0x10338eb0);
            label(1, ink, 0x10338ee0);
        } else if (const auto club = c.u32(staff + 0x24)) {
            clubName(club, message, 2000, 0x10338f08);
            label(1, ink, 0x10338f38);
        }
    }
    void link(Word action, Word payload, Word back) {
        extra({1, 0, 0, 12, 1, 0, 0, 0, action, payload, panel});
        c.set({{3, c.u32(current() + 0x24)}, {4, 2}, {5, 110}, {6, 0}, {7, 780}, {8, 0}, {9, 0}, {10, row}});
        owned<try_modern_display>(0x10719740, back);
    }
    void clubLink(Word nationalBack, Word clubBack) {
        if (const auto national = keep(15, c.u32(staff + 0x20)))
            link(2005, national, nationalBack);
        else if (const auto club = keep(15, c.u32(staff + 0x24)))
            link(2005, club, clubBack);
    }
    bool unassigned(Word back) {
        const auto group = std::int16_t(invoke<0x1073ffe0>(back, {manager.base, staff}));
        c.compare(0, group, -1);
        return group == -1;
    }
    void status() {
        c.set({{3, c.u32(humans)}, {4, staff}});
        owned<try_modern_human_manager>(0x10147e70, 0x10338f44);
        if (flag(c.r(3))) {
            if (unassigned(0x10338f58))
                invoke<0x10727890>(0x10338f70, {message, pool + 0x46e});
            else
                invoke<0x10727890>(0x10338f80, {message, pool + 0x479});
            label(2, style, 0x10338fb0);
            if (hasPassword(0x10338fbc, staff)) {
                allowContinue = false;
                keep(30, 0);
            }
            // Another group can have taken the manager since the label.
            if (unassigned(0x10338fd8))
                link(24, staff, 0x10339050);
            else
                clubLink(0x103390cc, 0x10339148);
            return;
        }
        c.set({{3, c.u32(humans)}, {4, staff}});
        owned<try_modern_human_manager>(0x10149170, 0x10339158);
        if (flag(c.r(3))) {
            if (hasPassword(0x1033916c, staff))
                invoke<0x10727890>(0x10339184, {message, pool + 0x48f});
            else
                invoke<0x10727890>(0x10339194, {message, pool + 0x4a4});
            label(2, style, 0x103391c4);
            link(24, staff, 0x10339230);
            return;
        }
        bool local = false;
        if (!flag(c.u8(inGame))) {
            const auto group = invoke<0x1073ffe0>(0x1033924c, {manager.base, staff});
            local = !flag(invoke<0x1073ff10>(0x10339258, {manager.base, group}));
        }
        if (local)
            invoke<0x10727890>(0x10339270, {message, pool + 0x4b0, pool + 0x130});
        else if (flag(c.u8(inGame)) && !flag(invoke<0x1073fdf0>(0x1033928c, {manager.base, staff})))
            invoke<0x10727890>(0x103392a4, {message, pool + 0x4b0, pool + 0x130});
        else
            invoke<0x10727890>(0x103392b4, {message, pool + 0x4db});
        label(2, style, 0x103392e4);
        clubLink(0x1033935c, 0x103393d8);
    }
    void list(Word top) {
        c.set(3, 3);
        owned<try_modern_graph_carbon>(0x1076d470, 0x10338d20);
        const auto visible = Word(divide_signed<4>(519 - top, c.r(3))) & 255;
        c.s.wr<1>(guest::reg::xer_ca, 1);
        keep(20, manager.base + 0x2c58);
        extra({0, 2, 0, Word(-1)});
        c.set({{3, c.u32(current() + 0x24)}, {4, 110}, {5, top}, {6, 780}, {7, 535}, {8, 3}, {9, 0}, {10, visible}});
        owned<try_modern_display>(0x107198c0, 0x10338d78);
        row = keep(18, 0);
        panel = keep(21, c.r(3));
        for (Word i = 0; i < ManagerSlots::capacity; ++i) {
            keep(19, i);
            const auto total = c.u32(slots.count);
            const auto base = keep(4, c.u32(slots.table));
            staff = keep(17, ManagerSlots::address(base, total, i));
            if (c.u8(staff + 0x6b) != 1) continue;
            details();
            status();
            keep(18, ++row);
        }
        keep(19, ManagerSlots::capacity);
    }
    void inactiveButton(Word footer, Word column, Word back) {
        extra({c.u16(ink), message});
        invoke<0x107445a0>(back, {manager.base, footer, column, 0, 48, c.u16(style), 44, 3});
    }
    void actions() {
        if (flag(c.u8(inGame))) {
            const auto first = keep(16, !std::int8_t(invoke<0x1073ea20>(0x103395b8, {manager.base})));
            const auto second = !std::int8_t(invoke<0x1073eb00>(0x103395d4, {manager.base, 0}));
            c.set({{3, Word(second)}, {4, first}});
            owned<try_modern_gui_utils>(0x1074b0a0, 0x103395ec);
            return;
        }
        keep(17, manager.base + 0x2c58);
        const auto bar = keep(16, footer(c.sp() + 0x68, 0x10339444));
        invoke<0x10727890>(0x10339454, {message, pool + 0x4e3});
        inactiveButton(bar, 0, 0x10339484);
        owned<try_modern_localization_lookup>(0x10727880, 0x10339488);
        if (std::int8_t(c.r(3)) == 10)
            invoke<0x1077dbf0>(0x103394a0, {message, pool + 0x4e8});
        else
            invoke<0x10727890>(0x103394b0, {message, pool + 0x4f1});
        if (c.u32(c.u32(humans) + 8) || !allowContinue) {
            inactiveButton(bar, 1, 0x103394f8);
        } else if (flag(invoke<0x1073fdf0>(0x10339514, {manager.base, c.u32(current() + 4)}))) {
            invoke<0x10727890>(0x10339528, {message, pool + 0x4db});
            extra({c.u16(ink), message, 25, 0});
            invoke<0x107444e0>(0x10339568, {manager.base, bar, 1, 0, 112, c.u16(style), 12, 3});
        } else {
            button(bar, 1, 25, 0x103395ac);
        }
    }
    void build() {
        save<15>();
        humans = load(31, -0x7a54);
        keep(30, 1);
        slots.count = load(22, -0x7be4);
        slots.table = load(16, -0x7be0);
        highlight = load(23, -0x7bd0);
        ink = load(24, -0x7bc8);
        style = load(25, -0x7bc4);
        message = load(26, -0x7bb8);
        inGame = load(27, -0x745c);
        manager.base = load(28, -0x7bb0);
        pool = load(29, -0x4e18);
        push(0x4a0);
        c.put16(c.sp() + 0x68, c.u16(c.r(2) - 0x38b0));
        const auto top = heading();
        if (invoke<0x103556e0>(0x10338cac, {0})) {
            list(top);
        } else {
            if (flag(c.u8(inGame)))
                invoke<0x10727890>(0x10338cdc, {message, pool + 0x40c});
            else
                invoke<0x10727890>(0x10338ccc, {message, pool + 0x386});
            extra({c.u16(ink), message, 0});
            c.set({{3, 110}, {4, top}, {5, 780}, {6, 535}, {7, 2}, {8, 0}, {9, 16}, {10, 4}});
            owned<try_modern_gui_utils>(0x1074a350, 0x10338d14);
        }
        actions();
        remember();
        finish<15>(0x4a0, c.r(3));
    }
};
inline void buildManagerList(State& s, Port* port) {
    ManagerRows(s, 0x10338b40, port).build();
}
} // namespace cm::aot::setup_start

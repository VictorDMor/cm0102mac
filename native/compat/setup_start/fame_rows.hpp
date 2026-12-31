#pragma once
#include "fame_events.hpp"
#include "manager_dialog.hpp"
#include "area_adapter.hpp"
#include "time_runtime_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
struct FameRows : ManagerDialog {
    using ManagerDialog::ManagerDialog;
    Word table{}, details{}, ranks{}, points{}, shade{}, border{}, highlight{};
    Word panel{}, row{}, categories{};
    std::int8_t selected{};

    Word display() const { return c.u32(current() + 0x24); }
    Word buffer() const { return c.sp() + 0xf4; }
    Word entry() const { return c.sp() + 0x7c; }

    void heading() {
        selected = std::int8_t(invoke<0x1073ef70>(0x1033fd5c, {manager.base, 0}));
        keep(16, Word(selected));
        invoke<0x10712d00>(0x1033fd64);
        invoke<0x10727890>(0x1033fd70, {message, pool + 0xc2b});
        const auto bright = keep(15, invoke<0x10355d30>(0x1033fd78, {1}));
        const auto normal = invoke<0x10355d30>(0x1033fd84, {0});
        invoke<0x10744250>(0x1033fd98, {manager.base, normal, bright, message});
        invoke<0x102a1070>(0x1033fda4, {4, 0});
        c.set({{3, Word(selected)}, {4, message}, {5, 2000}, {6, 0}});
        owned<try_modern_hall_of_fame>(0x10142a10, 0x1033fdb8);
        invoke<0x107442f0>(0x1033fdc4, {manager.base, message});
    }
    void menuTitle(bool files) {
        invoke<0x10727890>(files ? 0x103403b0 : 0x1033fdd0, {message, pool + (files ? 0xc21 : 0xc38)});
        extra({1, c.u16(ink), message, 0, 0});
        invoke<0x10744430>(files ? 0x103403f8 : 0x1033fe18,
                           {manager.base, files ? 655u : 110u, 145, files ? 780u : 235u, 165, 48,
                            c.u16(c.toc(-0x7bc4)), 12});
        if (!files) {
            keep(18, manager.base + 0x2c58);
            keep(17, manager.base + 0x24);
        }
    }
    Word menu(Word back, Word width) {
        extra({0, width, c.u16(border), c.r(3)});
        c.set({{3, display()}, {4, 0}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x107198c0, back);
        return c.r(3);
    }
    void item(Word list, Word action, Word value, Word back, bool active = false, bool disabled = false) {
        extra({16, c.u16(border), c.u16(shade), disabled ? 33u : 1u, 1, c.u16(highlight), message, 0,
               action, value, list});
        c.set({{3, display()}, {4, active ? 0x2002u : 2u}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, back);
    }
    // The global category is first. The rest are split into two
    // submenus by position in the localized list, 13 names each.
    void category(Word list, Word index, Word nameBack, Word activeBack, Word otherBack, unsigned actionReg) {
        c.set({{3, c.u8(categories + index)}, {4, buffer()}, {5, 200}, {6, 1}});
        owned<try_modern_hall_of_fame>(0x10142a10, nameBack);
        formatted(nameBack + 16, 0xc3d, buffer());
        const auto id = std::int8_t(c.u8(categories + index));
        if (selected == id) {
            item(list, 0, 0, activeBack, true);
        } else {
            if (!index) keep(15, c.u16(shade));
            else keep(actionReg, 46);
            item(list, 46, Word(id), otherBack);
        }
    }
    void menus() {
        menuTitle(false);
        const auto root = keep(28, menu(0x1033fe68, 304));
        c.set(3, 1);
        owned<try_modern_hall_of_fame>(0x101430a0, 0x1033fe74);
        categories = keep(29, c.r(3));
        category(root, 0, 0x1033fe8c, 0x1033ff1c, 0x1033ff94, 0);

        invoke<0x10727890>(0x1033ffa0, {message, pool + 0xc41});
        item(root, 0, 0, 0x10340010);
        const auto first = keep(30, menu(0x10340058, 48));
        for (Word i = 1; i < 14; ++i) {
            keep(15, i);
            category(first, keep(31, i), 0x10340080, 0x10340114, 0x10340190, 31);
        }
        keep(15, 14);
        invoke<0x10727890>(0x103401ac, {message, pool + 0xc4c});
        item(root, 0, 0, 0x1034021c);
        const auto second = keep(30, menu(0x10340264, 48));
        for (Word i = 14; i < 27; ++i) {
            keep(15, i);
            category(second, keep(28, i), 0x10340284, 0x10340318, 0x10340394, 28);
        }
        keep(15, 27);
        menuTitle(true);
        const auto files = keep(15, menu(0x10340440, 304));
        invoke<0x10727890>(0x10340450, {message, pool + 0xc57});
        item(files, 47, 0, 0x103404c4);
        invoke<0x10727890>(0x103404d0, {message, pool + 0xc64});
        if (flag(c.u8(c.toc(-0x745c))))
            item(files, 0, 0, 0x103405cc, false, true);
        else
            item(files, 48, 0, 0x10340554);
    }

    void text(Word column, Word color, Word label, Word back, bool centered = false) {
        extra({c.u16(color), label});
        invoke<0x107445a0>(back, {manager.base, panel, column, row, 1, 0, 1, centered ? 1u : 2u});
    }
    void number(Word column, Word color, Word label, Word back) {
        extra({c.u16(ink), label});
        invoke<0x107445a0>(back, {manager.base, panel, column, row, 48, c.u16(color), 12, 1});
    }
    void showDate() {
        auto& s = c.s;
        c.set(3, c.sp() + 0x68);
        service<0x1077f940, try_modern_time_runtime, time_runtime_entries>(
            0x10340728, s.time_runtime_original, s.time_runtime_entry_original,
            s.time_runtime_original_body, s.time_runtime_observer);
        const auto parts = c.r(3);
        const auto year = std::uint16_t(c.u32(parts + 20) + 1900);
        const auto day = std::int16_t(c.u32(parts + 12));
        const auto month = std::int8_t(c.u32(parts + 16));
        c.set({{3, c.sp() + 0x6c}, {4, Word(day)}, {5, Word(month)}, {6, year}, {7, Word(-1)}});
        owned<try_modern_date>(0x107158a0, 0x10340754);
        c.set({{3, c.sp() + 0x6c}, {4, buffer()}, {5, 200}, {6, 255}});
        owned<try_modern_date>(0x107164f0, 0x10340768);
        text(3, details, buffer(), 0x1034079c, true);
    }
    void records() {
        extra({0, 2, 0, Word(-1)});
        c.set({{3, display()}, {4, 110}, {5, 170}, {6, 780}, {7, 535}, {8, 5}, {9, c.sp() + 0x74}, {10, 20}});
        owned<try_modern_display>(0x107198c0, 0x10340614);
        panel = keep(15, c.r(3));
        keep(21, 0);
        keep(22, 0);
        for (row = 0; row < 100; ++row) {
            c.set({{3, c.u32(table)}, {4, Word(selected)}, {5, row}, {6, entry()}});
            owned<try_modern_hall_of_fame>(0x101407e0, 0x1034063c);
            // Pad the first screen to twenty ranks, then stop at the
            // first empty score. Recheck after drawing the ordinal.
            if (!c.u32(entry() + 0x68) && row >= 20) break;
            c.set({{3, row + 1}, {4, Word(-1)}});
            owned<try_modern_utils>(0x107467a0, 0x10340660);
            number(0, ranks, c.r(3), 0x10340690);
            if (c.u32(entry() + 0x68)) {
                formatted(0x103406ac, 0x26e, entry());
                text(1, ink, message, 0x103406dc);
                text(2, shade, entry() + 0x32, 0x10340710);
                const auto time = c.i32(entry() + 0x64);
                c.put32(c.sp() + 0x68, Word(time));
                if (time > 0) showDate();
                formatted(0x103407ac, 0xc6d, c.u32(entry() + 0x68));
                number(4, points, message, 0x103407dc);
            } else {
                number(4, points, pool + 0xc71, 0x10340814);
            }
            keep(22, row + 1);
            keep(21, row + 1);
        }
    }
    void scroll() {
        const auto offset = invoke<0x1073ef70>(0x10340834, {manager.base, 1});
        const auto index = std::int16_t(panel);
        const auto screen = keep(6, display());
        if (index != -1) {
            const auto area = keep(5, Word(index) * 0xbf0);
            c.set({{3, screen + area + 4}, {4, offset}});
            owned<try_modern_area>(0x107145f0, 0x10340860);
        }
        history(2, Word(index), 0x10340874);
        const auto first = !std::int8_t(invoke<0x1073ea20>(0x1034087c, {manager.base}));
        keep(13, first);
        const auto second = !std::int8_t(invoke<0x1073eb00>(0x10340898, {manager.base, 0}));
        c.set({{3, second}, {4, first}});
        owned<try_modern_gui_utils>(0x1074b0a0, 0x103408b0);
    }
    void build() {
        save<13>();
        const auto widths = load(5, -0x4ed0);
        points = load(19, -0x7bec);
        table = load(20, -0x7414);
        highlight = load(21, -0x7bd4);
        border = load(22, -0x7bcc);
        ranks = load(14, -0x7bdc);
        shade = load(23, -0x7bd0);
        details = load(13, -0x7bf4);
        ink = load(24, -0x7bc8);
        message = load(25, -0x7bb8);
        manager.base = load(26, -0x7bb0);
        pool = load(27, -0x4e18);
        push(0x210);
        keep(4, c.u32(widths));
        c.put32(c.sp() + 0x74, c.r(4));
        c.put8(c.sp() + 0x78, c.u8(widths + 4));
        c.set(3, c.sp() + 0xec);
        owned<try_modern_date>(0x10715880, 0x1033fd48);
        c.set(3, c.sp() + 0x6c);
        owned<try_modern_date>(0x10715880, 0x1033fd50);
        heading();
        menus();
        records();
        scroll();
        finish<13>(0x210, c.r(3));
    }
};
inline void buildHallOfFame(State& s, Port* port) {
    FameRows(s, 0x1033fcf0, port).build();
}
} // namespace cm::aot::setup_start

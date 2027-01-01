#pragma once
#include "preferences.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "localization_catalog_adapter.hpp"
#include "tactics_adapter.hpp"

namespace cm::aot::setup_start {
// The preference window has two stacked grids. Their column widths are
// separate five-byte records. The bottom buttons have their own two columns.
struct PreferenceFrame : Launch {
    using Launch::Launch;
    static constexpr Word base = 0x10330000;
    static constexpr Word languageWidths = 0x84, optionWidths = 0x7c;
    Word heading{}, muted{}, selected{}, buttons{}, text{}, edit{}, mode{};
    Word languages{}, top{}, bottom{}, views{}, currentSlot{}, selectors{}, grid{}, row{};
    Word local(Word offset) const { return c.sp() + offset; }
    void args(std::initializer_list<Word> values) {
        auto at = local(0x38);
        for (auto value : values) {
            c.put32(at, value);
            at += 4;
        }
    }
    Word view() const { return c.u32(views + Word(c.i16(currentSlot)) * 0x2c0); }
    Word normal() const { return c.u16(c.r(2) - 0x3890); }
    Word ink(int key) const { return c.u16(c.toc(key)); }
    Word caption(Word back, Word offset) { return invoke<0x10727890>(base + back, {text, pool + offset}); }
    Word colour(Word back, Word level) {
        c.set({{3, 0}, {4, level}, {5, 0}, {6, 0}});
        owned<try_modern_graph_carbon>(0x1076bb20, base + back);
        return c.r(3);
    }
    bool available(Word back, Word index) {
        c.set(3, index);
        owned<try_modern_localization_catalog>(0x10726da0, base + back);
        return flag(c.r(3));
    }
    void begin() {
        save<13>();
        heading = load(25, -0x7bd4);
        muted = load(26, -0x7bcc);
        selected = load(27, -0x7bd0);
        buttons = load(17, -0x7bc4);
        text = load(28, -0x7bb8);
        manager.base = load(29, -0x7bb0);
        pool = load(30, -0x4e18);
        push(0x1b0);
        if (!flag(c.u8(c.r(2) - 0x3892))) {
            const auto value = colour(0xd07c, 192);
            c.put16(c.r(2) - 0x3890, value);
            c.put8(c.r(2) - 0x3892, 1);
        }
        const Word first = c.toc(-0x4ebc), second = c.toc(-0x4ec0);
        const Word footer = c.u16(c.r(2) - 0x3894);
        const Word sizes = c.u32(first), last = c.u8(first + 4);
        const Word widths = c.u32(second), end = c.u8(second + 4);
        c.put16(local(0x68), footer);
        c.put32(local(languageWidths), sizes);
        c.put8(local(languageWidths + 4), last);
        c.put32(local(optionWidths), widths);
        c.put8(local(optionWidths + 4), end);
        edit = keep(21, invoke<0x1073ef70>(base + 0xd0c4, {manager.base, 0, widths, second, last, sizes, footer}));
        mode = keep(31, invoke<0x1073ef70>(base + 0xd0d8, {manager.base, 1}) & 255);
        languages = keep(20, 0);
        for (Word i = 0; i < 11; ++i) {
            if (available(0xd0f4, keep(13, i))) languages = keep(20, languages + 1);
        }
        c.set(13, 11);
        c.compare(0, 11, 11);
        invoke<0x10712e60>(base + 0xd124, {0});
    }
    struct Bounds { Word left, top, right, bottom; };
    Word panel(Word back, Bounds bounds, Word columns, Word widths, Word rows) {
        c.set({{3, view()}, {4, bounds.left}, {5, bounds.top}, {6, bounds.right}, {7, bounds.bottom},
               {8, columns}, {9, widths}, {10, rows}});
        owned<try_modern_display>(0x107198c0, base + back);
        return c.r(3);
    }
    void placeFrame() {
        currentSlot = manager.base + 0x2c58;
        views = manager.base + 0x24;
        if (present(mode)) {
            args({0, 2, 0, Word(-1)});
            panel(0xd178, {0, 0, 799, 599}, 1, 0, 1);
        }
        const Word height = languages < 2 ? 475 : 500;
        c.compare(0, int(languages), 2);
        top = keep(19, (600 - height) / 2);
        bottom = keep(18, top + height - 1);
        carry(600 - height, 1);
        const Word fill = colour(0xd1b8, 56);
        keep(23, currentSlot);
        keep(22, views);
        args({0, 48, fill, Word(-1)});
        panel(0xd208, {145, top, 744, bottom}, 1, 0, 1);
    }
    void headingAndVersion() {
        caption(0xd214, 0x9b);
        const auto title = c.toc(-0x7bc8);
        args({4});
        c.put32(local(0x3c), c.u16(title));
        c.put32(local(0x40), text);
        invoke<0x10744390>(base + 0xd250, {manager.base, 155, top + 10, 734, top + 55, 48, c.u16(heading), 12});
        owned<try_modern_graph_carbon>(0x10768810, base + 0xd254);
        c.set(5, c.r(3));
        caption(0xd264, 0x891);
        const auto body = c.toc(-0x7b10);
        args({1});
        c.put32(local(0x3c), c.u16(body));
        c.put32(local(0x40), text);
        invoke<0x10744390>(base + 0xd2a0, {manager.base, 165, top + 65, 555, top + 85, 1, 0, 1});
        caption(0xd2ac, 0x8a8);
        const auto reset = c.toc(-0x7bc8);
        args({1});
        c.put32(local(0x3c), c.u16(reset));
        c.put32(local(0x40), text);
        c.put32(local(0x44), 39);
        c.put32(local(0x48), 0);
        invoke<0x10744430>(base + 0xd2f8, {manager.base, 609, top + 65, 734, top + 85, 48, c.u16(buttons), 12});
    }
    void footer() {
        args({0, 1, 0, Word(-1)});
        const auto bar = keep(13, panel(0xd340, {155, bottom - 40, 734, bottom - 10}, 2, local(0x68), 1));
        for (Word column = 0; column < 2; ++column) {
            caption(column ? 0xd3a0 : 0xd350, column ? 0x785 : 0x544);
            args({ink(-0x7bc8), text, 40 + column, 0});
            invoke<0x107444e0>(base + (column ? 0xd3e4 : 0xd394),
                               {manager.base, bar, column, 0, 48, c.u16(buttons), 12, 3});
        }
        const auto coefficient = c.toc(-0x4ec4);
        args({1});
        c.set_f(1, c.f32(coefficient));
        c.put32(local(0x3c), bar);
        c.set({{3, 165}, {4, top + 95}, {5, 724}, {6, bottom - 60}, {7, local(0x78)},
               {8, local(0x74)}, {9, local(0x70)}, {10, local(0x6c)}});
        owned<try_modern_tactics>(0x103cbb30, base + 0xd41c);
    }
    Word gridPanel(Word back, Word widths) {
        args({0, 1, 0, Word(-1)});
        carry(languages ^ 1, 1);
        const auto rows = (languages >= 2 ? 15 : 14) + host_settings_rows();
        return panel(back, {170, top + 100, 719, bottom - 65}, 5, local(widths), rows);
    }
    void frame() {
        begin();
        placeFrame();
        headingAndVersion();
        footer();
        selectors = keep(24, gridPanel(0xd480, languageWidths));
        row = keep(17, 0);
        c.compare(0, int(languages), 1);
    }
};
} // namespace cm::aot::setup_start

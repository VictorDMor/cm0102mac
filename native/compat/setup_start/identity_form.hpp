#pragma once
#include "identity.hpp"
#include "display_adapter.hpp"

namespace cm::aot::setup_start {
struct IdentityForm : Identity {
    using Identity::Identity;
    static constexpr Word page = 0x10330000;
    Word staff{}, text{}, ink{}, muted{}, border{}, focus{}, panel{};
    void begin() {
        save<19>();
        manager.base = load(27, -0x7bb0);
        humans = load(22, -0x7a54);
        border = load(23, -0x7bdc);
        ink = load(24, -0x7bc8);
        muted = load(25, -0x7bc4);
        text = load(26, -0x7bb8);
        pool = load(28, -0x4e18);
        push(0xb0);
        const auto widths = c.u16(c.r(2) - 0x38ac);
        const auto last = keep(5, c.u8(c.r(2) - 0x38aa));
        const auto buttons = c.u16(c.r(2) - 0x38a8);
        c.put16(c.sp() + 0x6c, widths);
        c.put8(c.sp() + 0x6e, last);
        c.put16(c.sp() + 0x68, buttons);
        const auto value = invoke<0x1073ef70>(0x10339bd0, {manager.base, 0});
        keep(31, manager.base + 0x2c58);
        focus = keep(29, Word(std::int8_t(value)));
        const auto screen = keep(3, current());
        staff = keep(20, c.u32(screen + 4));
        invoke<0x10712d00>(0x10339bec);
        const auto background = keep(21, invoke<0x10355cf0>(0x10339bf0));
        const auto highlight = keep(19, invoke<0x10355d30>(0x10339bfc, {1}));
        const auto normal = invoke<0x10355d30>(0x10339c08, {0});
        invoke<0x10744250>(0x10339c1c, {manager.base, normal, highlight, background});
        invoke<0x102a1070>(0x10339c28, {4, 0});
        caption(0x9c34, 0x4f8);
        invoke<0x107442f0>(0x10339c40, {manager.base, text});
        keep(30, manager.base + 0x24);
    }
    void caption(Word back, Word offset) { invoke<0x10727890>(page + back, {text, pool + offset}); }
    void extra(std::initializer_list<Word> args) {
        Word at = c.sp() + 0x38;
        for (auto arg : args) {
            c.put32(at, arg);
            at += 4;
        }
    }
    void grid(Word back, Word row) {
        const bool footer = row == 4;
        const Word top = 217 + 62 * row;
        extra({0, footer ? 1u : 34u, footer ? 0u : c.u16(border), Word(-1)});
        c.set({{3, c.u32(current() + 0x24)},
               {4, footer ? 100u : 150u},
               {5, footer ? 555u : top},
               {6, footer ? 790u : 740u},
               {7, footer ? 590u : top + 60},
               {8, footer ? 2u : 3u},
               {9, c.sp() + (footer ? 0x68 : 0x6c)},
               {10, 1}});
        owned<try_modern_display>(0x107198c0, page + back);
        panel = keep(footer ? 19 : 21, c.r(3));
    }
    void label(Word back, Word column, Word colour) {
        extra({c.u16(colour), column ? pool + 0x511 : text});
        invoke<0x107445a0>(page + back, {manager.base, panel, column, 0, 1, 0, column ? 12u : 1u, 3});
    }
    void editor(Word back, Word row, Word buffer) {
        const auto colour = c.u16(ink);
        if (row == 0) keep(19, 0);
        if (row == 3) keep(19, colour);
        const bool masked = row >= 2;
        const bool active = focus == row;
        // The last three focus tests end in an arithmetic right shift.
        if (row) c.s.wr<1>(guest::reg::xer_ca, active);
        extra(
            {1, 0, 0, masked ? 0x81u : 1u, 3, colour, buffer, masked ? 50u : 26u, row == 2 ? 26u : 0u, 0, panel});
        c.set({{3, c.u32(current() + 0x24)},
               {4, active ? 24u : 8u},
               {5, 0},
               {6, 0},
               {7, 0},
               {8, 0},
               {9, 2},
               {10, 0}});
        owned<try_modern_display>(0x10719740, page + back);
    }
    void fields() {
        struct Row {
            Word grid, caption, offset, label, separator, editor;
        };
        constexpr Row rows[] = {{0x9c90, 0x9ca0, 0x503, 0x9cd0, 0x9d04, 0x9d88},
                                {0x9dd4, 0x9de4, 0x513, 0x9e14, 0x9e48, 0x9ed0},
                                {0x9f1c, 0x9f2c, 0x522, 0x9f5c, 0x9f90, 0xa028},
                                {0xa074, 0xa084, 0x539, 0xa0d4, 0xa128, 0xa1d4}};
        for (Word i = 0; i < 4; ++i) {
            const auto& row = rows[i];
            grid(row.grid, i);
            caption(row.caption, row.offset);
            // Recheck the password across the two label calls. Only
            // the confirmation editor itself disappears when it is empty.
            label(row.label, 0, i < 3 || hasPassword(0x1033a090) ? ink : muted);
            label(row.separator, 1, i < 3 || hasPassword(0x1033a0e0) ? ink : muted);
            if (i == 3 && !hasPassword(0x1033a134)) continue;
            const Word buffer = i < 2    ? c.u32(staff + 0x28 + 4 * i)
                                : i == 2 ? password(0x10339f9c)
                                         : password(0x1033a14c, true);
            editor(row.editor, i, buffer);
        }
    }
    void button(Word back, Word col, Word action) {
        extra({c.u16(ink), text, action, 0});
        invoke<0x107444e0>(page + back, {manager.base, panel, col, 0, 48, c.u16(muted), 12, 3});
    }
    void run() {
        begin();
        fields();
        grid(0xa21c, 4);
        caption(0xa22c, 0x544);
        button(0xa26c, 0, 27);
        caption(0xa278, 0x54b);
        button(0xa2b8, 1, Word(-3));
        finish<19>(0xb0, c.r(3));
    }
};
inline void buildIdentity(State& s, Port* port) {
    IdentityForm(s, 0x10339b80, port).run();
}
} // namespace cm::aot::setup_start

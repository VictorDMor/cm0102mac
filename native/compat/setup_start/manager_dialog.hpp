#pragma once
#include "identity.hpp"
#include "database_adapter.hpp"
#include "display_adapter.hpp"
#include "gui_utils_adapter.hpp"

namespace cm::aot::setup_start {
// The club and resume questions use the same footer and text panel.
// Text entry shares the footer, with a separate inactive OK control.
struct ManagerDialog : Identity {
    using Identity::Identity;
    Word ink{}, style{};
    void extra(std::initializer_list<Word> values) {
        auto at = c.sp() + 0x38;
        for (Word value : values) {
            c.put32(at, value);
            at += 4;
        }
    }
    void name(Word staff, Word back) {
        c.set({{3, staff}, {4, message}, {5, 2000}, {6, 1}});
        owned<try_modern_database>(0x100caeb0, back);
    }
    void title(unsigned saved, Word back, Word label) {
        const auto highlight = keep(saved, invoke<0x10355d30>(back, {1}));
        const auto normal = invoke<0x10355d30>(back + 12, {0});
        invoke<0x10744250>(back + 0x20, {manager.base, normal, highlight, message});
        invoke<0x102a1070>(back + 0x2c, {4, 0});
        invoke<0x10727890>(back + 0x38, {message, pool + label});
        invoke<0x107442f0>(back + 0x44, {manager.base, message});
    }
    void prompt(Word back) {
        extra({c.u16(ink), message, 0});
        c.set({{3, 110}, {4, 145}, {5, 780}, {6, 535}, {7, 2}, {8, 0}, {9, 16}, {10, 4}});
        owned<try_modern_gui_utils>(0x1074a350, back);
    }
    Word footer(Word widths, Word back) {
        extra({0, 1, 0, Word(-1)});
        c.set({{3, c.u32(current() + 0x24)}, {4, 100}, {5, 555}, {6, 790}, {7, 590}, {8, 2}, {9, widths}, {10, 1}});
        owned<try_modern_display>(0x107198c0, back);
        return c.r(3);
    }
    void button(Word panel, Word column, Word action, Word back) {
        extra({c.u16(ink), message, action, 0});
        invoke<0x107444e0>(back, {manager.base, panel, column, 0, 48, c.u16(style), 12, 3});
    }
    void question(Word firstAction, Word back) {
        prompt(back);
        const auto panel = keep(25, footer(c.sp() + 0x48, back + 0x4c));
        invoke<0x10727890>(back + 0x5c, {message, pool + 0x23d});
        button(panel, 0, firstAction, back + 0x9c);
        invoke<0x10727890>(back + 0xa8, {message, pool + 0x239});
        button(panel, 1, firstAction + 1, back + 0xe8);
    }
};
} // namespace cm::aot::setup_start

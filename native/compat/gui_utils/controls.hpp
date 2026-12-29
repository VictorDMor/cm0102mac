#pragma once
#include "call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::gui_utils {
// Bottom navigation bar. The two halves have independent enabled states.
inline void navigation(State& s, SemanticDependencyDispatch* port) {
    Call call(s, 0x1074b0a0, port);
    auto& c = call.cpu;
    call.save<25>();
    const Word previous = c.r(3), next = c.r(4), display = c.toc(-0x7bb0);
    const Word border = c.toc(-0x7bc4), ink = c.toc(-0x7bc8), strings = c.toc(-0x3e28);
    c.set({{25, previous}, {26, next}, {28, border}, {29, ink}, {30, strings}, {31, display}});
    call.push(0x840);
    const Word label = call.local(0x4c);
    const auto first = c.u16(c.r(2) - 0x3588), second = c.u16(c.r(2) - 0x3586);
    c.put16(call.local(0x48), first);
    c.put16(call.local(0x4a), second);
    call.arguments({0, 1, 0, ~Word{}});
    c.set({{4, 100}, {5, 555}, {6, 790}, {7, 590}, {8, 2}, {9, call.local(0x4a)}, {10, 1}});
    const Word table = call.table(display, 0x1074b124);
    c.set(27, table);
    const auto cell = [&](Word column, Word flag, Word caption, Word format, Word active, Word inactive) {
        c.set({{3, label}, {4, strings + caption}});
        call.owned<try_modern_localization_format>(0x10727890, format);
        call.record(Word(std::int8_t(flag)));
        const bool enabled = std::int8_t(flag) != 0;
        call.arguments({c.u16(ink), label});
        if (enabled) {
            c.put32(call.local(0x40), Word(-2) - column);
            c.put32(call.local(0x44), 0);
        }
        c.set({{3, display}, {4, table}, {5, column}, {6, 0}, {7, 0x30}, {8, c.u16(border)},
               {9, enabled ? 12u : 44u}, {10, 3}, {25, 1}});
        call.owned<try_modern_screen_manager>(enabled ? 0x107444e0 : 0x107445a0, enabled ? active : inactive);
    };
    cell(0, previous, 0x21, 0x1074b134, 0x1074b184, 0x1074b1c0);
    cell(1, next, 0x26, 0x1074b1cc, 0x1074b218, 0x1074b250);
    call.finish<25>(0x840, 1);
}

struct Arrow {
    Word glyph, caption, format, icon, plain;
};

// Right to left: last, next, page number, previous and first. The
// outer buttons are optional. The returned edge reserves both positions.
inline void arrows(State& s, SemanticDependencyDispatch* port) {
    Call call(s, 0x1074b270, port);
    auto& c = call.cpu;
    call.save<18>();
    Word right = c.r(3);
    const Word top = c.r(4), page = c.r(5), maximum = c.r(6);
    const Word first = c.r(7), previous = c.r(8), next = c.r(9), last = c.r(10);
    const Word buffer = c.toc(-0x7bb8), icons = c.toc(-0x740c), theme = c.toc(-0x7bdc);
    const Word ink = c.toc(-0x7bc8), strings = c.toc(-0x3e28), display = c.toc(-0x7bb0);
    call.record(last);
    c.set({{18, right}, {19, top}, {20, page}, {21, maximum}, {22, first}, {23, previous}, {24, next},
           {25, last}, {26, buffer}, {27, icons}, {28, theme}, {29, ink}, {30, strings}, {31, display}});
    call.push(0x90);
    const auto button = [&](Word edge, Word action, bool enabled, Arrow arrow) {
        const auto font = c.i32(icons);
        c.compare(0, font, -1);
        const bool plain = font == -1;
        if (!plain) {
            c.set({{3, buffer}, {4, strings + 0x2b}, {5, arrow.glyph}});
            call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
                arrow.format, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
        }
        c.s.wr<1>(guest::reg::xer_ca, !enabled);
        call.arguments({Word(plain), c.u16(ink), plain ? strings + arrow.caption : buffer, enabled ? action : 0, 0});
        c.set({{3, display}, {4, edge - 20}, {5, top}, {6, edge}, {7, top + 20}, {8, 0x30},
               {9, c.u16(theme)}, {10, 12}});
        call.owned<try_modern_screen_manager>(0x10744430, plain ? arrow.plain : arrow.icon);
    };
    const bool forward = std::int16_t(page) < std::int16_t(maximum);
    if (last) {
        button(right, last, forward, {47, 0x2e, 0x1074b2d8, 0x1074b334, 0x1074b39c});
        right -= 22;
        c.set(18, right);
    }
    button(right, next, forward, {43, 0x31, 0x1074b3bc, 0x1074b418, 0x1074b480});

    // Reserve the width of the largest label even when showing page one.
    const Word total = Word(std::int16_t(maximum));
    right -= 22;
    c.set({{18, right}, {21, total}, {3, buffer}, {4, strings + 0x33}, {5, total}, {6, total}});
    call.owned<try_modern_localization_format>(0x10727890, 0x1074b49c);
    c.set({{3, 2}, {4, buffer}});
    call.owned<try_modern_graph_carbon>(0x1076d1e0, 0x1074b4a8);
    const Word width = c.r(3) + 10;
    c.set({{24, width}, {3, buffer}, {4, strings + 0x33}, {5, Word(std::int16_t(page))}, {6, total}});
    call.owned<try_modern_localization_format>(0x10727890, 0x1074b4c0);
    call.arguments({2, c.u16(c.toc(-0x7bd0)), buffer});
    c.set({{3, display}, {4, right - width}, {5, top}, {6, right}, {7, top + 20}, {8, 2}, {9, 0}, {10, 12}});
    call.owned<try_modern_screen_manager>(0x10744390, 0x1074b4fc);
    right -= width + 2;
    c.set(18, right);
    const bool back = std::int16_t(page) > 1;
    button(right, previous, back, {42, 0x56, 0x1074b520, 0x1074b57c, 0x1074b5e0});
    c.compare(0, std::int32_t(first), 0);
    if (first) button(right - 22, first, back, {46, 0x58, 0x1074b604, 0x1074b660, 0x1074b6c4});
    call.finish<18>(0x90, right - 42);
}
} // namespace cm::aot::gui_utils

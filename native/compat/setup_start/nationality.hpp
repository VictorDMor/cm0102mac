#pragma once
#include "leagues.hpp"
#include "area_adapter.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::setup_start {
inline void openTeamSelection(State& s, Port* port) {
    Launch call(s, 0x1033b2e0, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    call.manager.base = call.load(31, -0x7bb0);
    call.push(0x40);
    if (call.flag(
            call.invoke<0x1073e4b0>(0x1033b310, {call.manager.base, c.toc(-0x4e90), c.toc(-0x4e94), 0, 0, 0}))) {
        call.history(0, c.u32(c.toc(-0x64c4)), 0x1033b330);
        call.history(1, 0, 0x1033b344);
        call.history(2, 0, 0x1033b358);
    }
    call.restore<31>(0x40);
}

struct NationalityEvents : Launch {
    using Launch::Launch;
    Word run() {
        save<32>();
        spill(31);
        manager.base = load(31, -0x7bb0);
        spill(30);
        const auto event = keep(30, c.r(3));
        const auto index = std::int16_t(event);
        c.compare(0, index, -1);
        push(0x40);
        if (index != -1) {
            const auto panel = std::int16_t(invoke<0x1073ef70>(0x1033b0d4, {manager.base, 1}));
            const auto scroll = invoke<0x10743510>(0x1033b0e0, {manager.base, Word(panel)});
            history(0, scroll, 0x1033b0f4);
        }
        const auto screen = manager.base + Word(c.i16(manager.base + 0x2c58)) * 0x2c0;
        const auto dialog = keep(3, c.u32(screen + 0x24));
        const auto control = dialog + 0xba864 + Word(index) * 0x17c;
        if (index != -1) keep(5, dialog + 0xc0000);
        const int id = index == -1 ? 0 : std::int16_t(c.u32(control + 8));
        const int action = id ? id : c.i16(manager.fallback());
        keep(4, Word(action));
        c.compare(0, action, 28);
        if (action == 28 || action == 29) {
            if (action == 29) c.compare(0, action, 29);
            history(3, action == 28, action == 28 ? 0x1033b15c : 0x1033b1bc);
            return Word(-11);
        }
        if (action == 30) {
            c.compare(0, index, -1);
            keep(4, Word(index));
            const auto staff = keep(5, c.u32(screen + 4));
            c.put32(staff + 0xc, index == -1 ? 0 : c.u32(control + 0x48));
            return Word(-11);
        }
        c.compare(0, action, -3);
        if (action == -3) {
            if (index != -1) keep(3, control + 0x579c);
            if (!id) keep(3, manager.base + 0x260000);
            invoke<0x1033b2e0>(0x1033b288);
            return handled;
        }
        const auto menu = invoke<0x102a54b0>(0x1033b298, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x1033b2ac, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void handleNationalityEvent(State& s, Port* port) {
    NationalityEvents call(s, 0x1033b0a0, port);
    call.restore<30>(0x40, call.run());
}

struct NationalityList : LeagueCall {
    using LeagueCall::LeagueCall;
    Word upper{}, bright{}, normal{}, staff{}, panel{}, visible{}, count{}, row{}, column{};
    bool all{};
    Word major() const { return c.sp() + 0xf8; }
    Word choices() const { return c.sp() + 0x17c; }
    void prepare() {
        save<13>();
        const auto defaults = c.toc(-0x4e88);
        upper = load(25, -0x62bc);
        bright = load(26, -0x7bd0);
        normal = load(27, -0x7bc8);
        text = load(28, -0x7bb8);
        manager.base = load(29, -0x7bb0);
        pool = load(30, -0x4e18);
        push(0x5f0);
        // The last word of the static initializer terminates the major
        // list. Its preceding 32 slots are replaced by database IDs.
        for (Word i = 0; i < 128; i += 4)
            c.put32(major() + i, c.u32(defaults + i));
        ctr(0);
        const auto widths = c.u16(c.r(2) - 0x38a4);
        const auto labels = c.u16(c.r(2) - 0x38a2);
        c.put32(c.sp() + 0x588, widths);
        c.put16(major() + 128, c.u16(defaults + 128));
        c.put32(c.sp() + 0x58c, labels);
        c.put16(major() + 130, c.u16(defaults + 130));
        constexpr int slots[] = {-0x7508, -0x7650, -0x7510, -0x7b68, -0x653c, -0x7590, -0x750c, -0x7a10,
                                 -0x7594, -0x7a00, -0x7af4, -0x7598, -0x7a28, -0x65c8, -0x75c4, -0x759c,
                                 -0x7a14, -0x7a24, -0x7578, -0x7504, -0x75a8, -0x79fc, -0x7574, -0x758c,
                                 -0x7a1c, -0x66a4, -0x74e4, -0x7a18, -0x7514, -0x75b0, -0x7a20, -0x757c};
        constexpr unsigned held[] = {21, 20, 19, 18, 17, 16, 15, 13, 12, 11, 10, 9, 8, 7, 6, 5,
                                     4,  3,  0,  0,  31, 24, 23, 0,  0,  0,  0,  0, 0, 0, 0, 22};
        for (unsigned i = 0; i < std::size(slots); ++i) {
            const auto id = c.u32(c.toc(slots[i]));
            c.put32(major() + 4 * i, id);
            if (held[i]) keep(held[i], id);
            if (i == 19) c.put32(c.sp() + 0x590, id);
            if (i >= 23) c.put32(c.sp() + 0x564 + 4 * (i - 23), id);
        }
        c.put16(c.sp() + 0x68, widths);
        c.put16(c.sp() + 0x6a, labels);
        const auto mode = invoke<0x1073ef70>(0x1033a9e0, {manager.base, 3});
        keep(23, manager.base + 0x2c58);
        all = keep(19, Word(std::int8_t(mode))) != 0;
        const auto screen = keep(3, manager.base + Word(c.i16(manager.base + 0x2c58)) * 0x2c0);
        staff = keep(18, c.u32(screen + 4));
        invoke<0x10712d00>(0x1033a9fc);
        const auto background = keep(15, invoke<0x10355cf0>(0x1033aa00));
        const auto selected = keep(13, invoke<0x10355d30>(0x1033aa0c, {1}));
        const auto colour = invoke<0x10355d30>(0x1033aa18, {0});
        invoke<0x10744250>(0x1033aa2c, {manager.base, colour, selected, background});
        invoke<0x102a1070>(0x1033aa38, {4, 0});
        caption(0x1033aa44, 0x641);
        invoke<0x107442f0>(0x1033aa50, {manager.base, text});
    }
    void caption(Word back, Word offset) { invoke<0x10727890>(back, {text, pool + offset}); }
    void extra(std::initializer_list<Word> args) {
        Word dest = c.sp() + 0x38;
        for (auto arg : args) {
            c.put32(dest, arg);
            dest += 4;
        }
    }
    void option(Word menu, bool full) {
        const bool selected = full == all;
        caption(full ? 0x1033ab04 : 0x1033ac10, full ? 0x65b : 0x668);
        flag(c.r(19));
        extra({16, c.u16(c.toc(-0x7bcc)), c.u16(bright), 1, 1, c.u16(c.toc(-0x7bd4)), text, 0,
               selected ? 0u
               : full   ? 28u
                        : 29u,
               0, menu});
        c.set({{3, display()}, {4, selected ? 0x2002u : 2u}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        const auto back = full ? (selected ? 0x1033ab84 : 0x1033ac04) : (selected ? 0x1033ac90 : 0x1033ad10);
        owned<try_modern_display>(0x10719740, back);
    }
    void headings() {
        caption(0x1033aa5c, 0x654);
        extra({1, c.u16(normal), text, 0, 0});
        const auto filter =
            invoke<0x10744430>(0x1033aaa4, {manager.base, 655, 145, 780, 165, 48, c.u16(c.toc(-0x7bc4)), 12});
        keep(22, manager.base + 0x24);
        extra({0, 0x130, c.u16(c.toc(-0x7bcc)), filter});
        c.set({{3, display()}, {4, 0}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x107198c0, 0x1033aaf4);
        const auto menu = keep(13, c.r(3));
        option(menu, true);
        option(menu, false);
        c.set(3, 3);
        owned<try_modern_graph_carbon>(0x1076d470, 0x1033ad18);
        visible = keep(13, Word(divide_signed<4>(349, c.r(3))) & 255);
        extra({0, 2, 0, Word(-1)});
        c.set({{3, display()}, {4, 110}, {5, 170}, {6, 780}, {7, 535}, {8, 4}, {9, c.sp() + 0x68}, {10, visible}});
        owned<try_modern_display>(0x107198c0, 0x1033ad6c);
        panel = keep(24, c.r(3));
    }
    void collect() {
        column = keep(17, 0);
        row = keep(16, 0);
        count = keep(15, 0);
        const auto total = c.i32(c.toc(-0x7b04));
        ctr(total);
        c.compare(0, total, 0);
        c.set({{4, 0}, {6, 0}, {7, 0}});
        if (total > 0) {
            const auto base = keep(5, c.u32(c.toc(-0x7b98)));
            keep(8, major());
            keep(3, choices());
            for (int i = 0; i < total; ++i) {
                const Word id = all ? Word(i) : c.u32(major() + i * 4);
                if (!all && id == Word(-1)) break;
                const auto nation = keep(9, base + id * 0x128);
                if (c.u32(nation + 0x74)) {
                    if (count == 250) {
                        c.compare(0, count, 250);
                        message = c.toc(-0x7ba8);
                        alert({0xd06, 0x74, 0x6c, 0x1033ae00}, c.toc(-0x7bac));
                        break;
                    }
                    c.put32(choices() + 4 * count, nation);
                    keep(15, ++count);
                }
                keep(7, 4 * (i + 1));
                ctr(total - i - 1);
            }
        }
        c.compare(0, count, 0);
        if (count) {
            c.set({{3, choices()}, {4, count}, {5, 4}, {6, c.toc(-0x4e8c)}});
            owned<try_modern_qsort4x>(0x10768300, 0x1033ae74);
        }
    }
    void nationalityText(Word nation) {
        auto& s = c.s;
        owned<try_modern_localization_lookup>(0x10727880, 0x1033ae8c);
        const auto language = std::int8_t(c.r(3));
        c.compare(0, language, 7);
        const bool translated = language == 7;
        if (translated) invoke<0x10168a00>(0x1033aeac, {nation, c.sp() + 0x94, 100, 12});
        c.set({{3, text}, {4, pool + 0x26e}, {5, translated ? c.sp() + 0x94 : nation + 0xfb}});
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            translated ? 0x1033aebc : 0x1033aed0, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        const auto initial = c.u8(text + 2);
        c.put8(text + 2, initial == 0xff ? initial : c.u8(upper + initial));
    }
    void list() {
        keep(21, text + 2);
        keep(31, choices());
        for (Word i = 0;; ++i) {
            keep(20, i);
            c.compare(0, i, count);
            if (i == count) break;
            const auto nation = keep(19, c.u32(choices() + 4 * i));
            nationalityText(nation);
            const auto current = c.u32(staff + 0xc);
            c.compare_logical(0, nation, current);
            const bool selected = current == nation;
            extra({c.u16(normal), text, 30, nation});
            invoke<0x107444e0>(selected ? 0x1033af3c : 0x1033af80,
                               {manager.base, panel, column, row, selected ? 0x801u : 1u, 0, 1, 3});
            if (selected) keep(14, row);
            extra({c.u16(bright), c.u32(nation + 0x74) + 12});
            invoke<0x107445a0>(0x1033afb8, {manager.base, panel, column + 1, row, 1, 0, 12, 2});
            column += 2;
            if (column > 3) {
                column = 0;
                keep(16, ++row);
            }
            keep(17, column);
            keep(31, choices() + 4 * (i + 1));
        }
    }
    void navigation() {
        if (present(invoke<0x1073ef70>(0x1033afe8, {manager.base, 2}))) {
            // With no visible match, the original still centres on the
            // caller's r14. The area clamps the resulting scroll position.
            history(0, c.r(14) - visible / 2, 0x1033b008);
            history(2, 0, 0x1033b01c);
        }
        const auto scroll = invoke<0x1073ef70>(0x1033b028, {manager.base, 0});
        const auto index = std::int16_t(panel);
        c.set(4, Word(c.i16(manager.base + 0x2c58)) * 0x2c0);
        c.set(6, display());
        c.compare(0, index, -1);
        if (index != -1) {
            const Word offset = Word(index) * 0xbf0;
            c.set({{3, c.r(6) + offset + 4}, {4, scroll}, {5, offset}});
            owned<try_modern_area>(0x107145f0, 0x1033b054);
        }
        history(1, Word(index), 0x1033b068);
        const auto previous = invoke<0x1073eb00>(0x1033b074, {manager.base, 0});
        c.set({{3, !std::int8_t(previous)}, {4, 1}});
        owned<try_modern_gui_utils>(0x1074b0a0, 0x1033b08c);
    }
};
inline void buildNationality(State& s, Port* port) {
    NationalityList call(s, 0x1033a780, port);
    call.prepare();
    call.headings();
    call.collect();
    call.list();
    call.navigation();
    call.finish<13>(0x5f0, call.c.r(3));
}
} // namespace cm::aot::setup_start

#pragma once
#include "leagues.hpp"
#include "allocator_adapter.hpp"
#include "area_adapter.hpp"
#include "database_adapter.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::setup_start {
struct TeamEvents : LeagueCall {
    using LeagueCall::LeagueCall;

    Word run() {
        save<27>();
        const auto event = keep(28, c.r(3));
        manager.base = load(31, -0x7bb0);
        push(0x50);
        const auto index = std::int16_t(event);
        c.compare(0, index, -1);
        if (index != -1) {
            const auto panel = std::int16_t(invoke<0x1073ef70>(0x1033bba0, {manager.base, 2}));
            const auto scroll = invoke<0x10743510>(0x1033bbac, {manager.base, Word(panel)});
            history(1, scroll, 0x1033bbc0);
        }
        keep(30, manager.base + 0x2c58);
        keep(29, manager.base + 0x24);
        const auto field = [&](Word table, Word offset) {
            return index == -1 ? 0u : c.u32(table + 0xba864 + Word(index) * 0x17c + offset);
        };
        const auto action = [&](Word table) {
            const auto id = std::int16_t(field(table, 8));
            return id ? id : c.i16(manager.fallback());
        };
        const auto command = action(keep(4, display()));
        c.compare(0, command, 31);
        if (command == 31) {
            c.compare(0, index, -1);
            const auto country = keep(27, field(c.r(4), 0x48));
            const auto current = invoke<0x1073ef70>(0x1033bc48, {manager.base, 0});
            c.compare_logical(0, country, current);
            if (country != current) {
                // The callback may have changed the active table.
                c.compare(0, index, -1);
                history(0, field(display(), 0x48), 0x1033bc90);
                history(1, 0, 0x1033bca4);
                return Word(-11);
            }
        }
        const auto next = action(display());
        c.compare(0, next, -3);
        if (next == -3) return 0;
        const auto menu = invoke<0x102a54b0>(0x1033bd0c, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x1033bd20, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void handleTeamEvent(State& s, Port* port) {
    TeamEvents call(s, 0x1033bb70, port);
    call.finish<27>(0x50, call.run());
}

struct TeamList : LeagueCall {
    using LeagueCall::LeagueCall;
    Word clubs{}, country{}, ink{}, bright{}, border{}, menuInk{}, panel{}, items{}, count{}, column{}, row{};
    Word groups() const { return c.sp() + 0x78; }
    void extra(std::initializer_list<Word> args) {
        Word dest = c.sp() + 0x38;
        for (auto arg : args) {
            c.put32(dest, arg);
            dest += 4;
        }
    }
    template <Word Entry> Word heap(Word back, Word arg) {
        auto& s = c.s;
        c.set(3, arg);
        service<Entry, try_modern_allocator, allocator_entries>(back, s.allocator_original,
                                                                s.allocator_entry_original,
                                                                s.allocator_original_resume, s.allocator_observer);
        return c.r(3);
    }
    Word database(Word entry, Word back, Word record) {
        c.set(3, record);
        owned<try_modern_database>(entry, back);
        return c.r(3);
    }
    void begin() {
        save<13>();
        const auto widths = c.toc(-0x4e98);
        manager.base = load(25, -0x7bb0);
        clubs = load(14, -0x7b50);
        menuInk = load(20, -0x7bd4);
        border = load(21, -0x7bcc);
        bright = load(22, -0x7bd0);
        descriptors = load(23, -0x7b44);
        ink = load(13, -0x7bc8);
        text = load(24, -0x7bb8);
        pool = load(26, -0x4e18);
        push(0x1c0);
        const auto columns = keep(5, c.u32(widths));
        const auto last = c.u16(widths + 4);
        c.put32(c.sp() + 0x70, columns);
        c.put16(c.sp() + 0x74, last);
        country = keep(27, invoke<0x1073ef70>(0x1033b3c4, {manager.base, 0}));
        invoke<0x10712d00>(0x1033b3cc);
        const auto background = keep(16, invoke<0x10355cf0>(0x1033b3d0));
        const auto highlight = keep(15, invoke<0x10355d30>(0x1033b3dc, {1}));
        const auto normal = invoke<0x10355d30>(0x1033b3e8, {0});
        invoke<0x10744250>(0x1033b3fc, {manager.base, normal, highlight, background});
        invoke<0x102a1070>(0x1033b408, {4, 0});
        invoke<0x10727890>(0x1033b414, {text, pool + 0x677});
        invoke<0x107442f0>(0x1033b420, {manager.base, text});
    }
    Word submenu(Word parent, Word style, Word back) {
        extra({0, style, c.u16(border), parent});
        c.set({{3, display()}, {4, 0}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x107198c0, back);
        return c.r(3);
    }
    enum class Item { direct, heading, nested };
    Word menuItem(Word parent, Word nation, Item kind) {
        const Word back = kind == Item::direct ? 0x1033b788 : kind == Item::heading ? 0x1033b5a4 : 0x1033b6bc;
        const auto selected = c.u16(bright), normal = c.u16(menuInk);
        if (kind == Item::direct) {
            keep(18, selected);
            keep(17, normal);
        }
        extra({16, c.u16(border), selected, 1, 1, normal, nation ? nation + 0xae : text, 0, nation ? 31u : 0u,
               nation, parent});
        c.set({{3, display()}, {4, 2}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0}, {10, 0}});
        owned<try_modern_display>(0x10719740, back);
        return c.r(3);
    }
    Word playableCountry(Word order, bool grouped = false) {
        const auto offset = Word(c.i8(order)) * stride;
        const auto nation = c.u32(descriptors + offset);
        if (grouped) keep(18, nation);
        return present(nation) && test(c.u8(nation + 0x120) & LeagueNation::playable) ? nation : 0;
    }
    void filter() {
        invoke<0x10727890>(0x1033b440, {text, pool + 0x683});
        extra({1, c.u16(ink), text, 0, 0});
        const auto button =
            invoke<0x10744430>(0x1033b488, {manager.base, 110, 145, 235, 165, 48, c.u16(c.toc(-0x7bc4)), 12});
        keep(19, manager.base + 0x2c58);
        const auto menu = keep(28, submenu(button, 0x130, 0x1033b4d8));
        c.set(3, 0);
        owned<try_modern_key_nation>(0x10192f30, 0x1033b4e4);
        const auto order = keep(16, c.r(3));
        c.set({{3, groups()}, {4, 1}, {5, order}, {6, 0}});
        owned<try_modern_key_nation>(0x101932f0, 0x1033b500);
        c.set(3, groups());
        owned<try_modern_key_nation>(0x101933f0, 0x1033b508);
        const auto total = std::int8_t(c.r(3));
        keep(29, Word(total));
        c.compare(0, total, 1);
        keep(15, 0);
        if (total <= 1) {
            for (Word i = 0; i < rows; ++i) {
                if (const auto nation = playableCountry(order + i)) menuItem(menu, nation, Item::direct);
                keep(15, i + 1);
                keep(16, order + i + 1);
                c.compare(0, i + 1, rows);
            }
            return;
        }
        for (int group = 0;; ++group) {
            keep(15, group);
            c.compare(0, group, total);
            if (group == total) break;
            c.set({{3, groups()}, {4, text}, {5, 2000}, {6, Word(group)}});
            owned<try_modern_key_nation>(0x10193420, 0x1033b530);
            const auto heading = menuItem(menu, 0, Item::heading);
            const auto child = keep(30, submenu(heading, 0x30, 0x1033b5f0));
            keep(31, order);
            keep(17, 0);
            for (Word i = 0; i < rows; ++i) {
                const auto nation = playableCountry(order + i, true);
                if (nation) {
                    c.set({{3, groups()}, {4, nation}});
                    owned<try_modern_key_nation>(0x101934f0, 0x1033b630);
                    const auto owner = std::int8_t(c.r(3));
                    c.compare(0, group, owner);
                    if (owner == group) menuItem(child, nation, Item::nested);
                }
                keep(17, i + 1);
                keep(31, order + i + 1);
                c.compare(0, i + 1, rows);
            }
        }
    }
    void grid() {
        const auto playable = c.i32(load(3, -0x62b4));
        Word top = keep(15, 145);
        c.compare(0, playable, 1);
        if (playable > 1) {
            filter();
            top = keep(15, 170);
        }
        c.set(3, 3);
        owned<try_modern_graph_carbon>(0x1076d470, 0x1033b7a4);
        const Word visible = Word(divide_signed<4>(535 - top - 16, c.r(3))) & 255;
        c.s.wr<1>(guest::reg::xer_ca, 1);
        keep(18, manager.base + 0x24);
        keep(30, manager.base + 0x2c58);
        extra({0, 2, 0, Word(-1)});
        c.set({{3, display()}, {4, 110}, {5, top}, {6, 780}, {7, 535}, {8, 6}, {9, c.sp() + 0x70}, {10, visible}});
        owned<try_modern_display>(0x107198c0, 0x1033b800);
        panel = keep(16, c.r(3));
        column = keep(20, 0);
        row = keep(21, 0);
    }
    bool collect() {
        items = keep(28, heap<0x10775130>(0x1033b818, c.u32(clubs) * 4));
        if (!test(items)) {
            compat::source_alert_from(
                *this, [&] { return pool; }, [&] { return c.toc(-0x7ba8); }, {0xe12, 0x84, 0x68, 0x1033b838},
                {13, 23, 36});
            c.put8(load(3, -0x7bac), 0);
            return false;
        }
        count = keep(23, 0);
        keep(15, 0);
        for (Word i = 0;; ++i) {
            keep(19, i);
            const auto offset = keep(17, i * 0x248);
            const auto total = c.i32(clubs);
            c.compare(0, std::int32_t(i), total);
            if (std::int32_t(i) >= total) break;
            const auto club = keep(29, c.u32(c.toc(-0x7be8)) + offset);
            const auto nation = c.u32(club + 0x2c);
            c.compare_logical(0, nation, country);
            if (nation != country) continue;
            if (!flag(database(0x100d3c40, 0x1033b8b0, club))) continue;
            if (flag(database(0x100c7d00, 0x1033b8c0, club))) continue;
            c.put32(items + 4 * count, club);
            keep(23, ++count);
            keep(15, 4 * count);
        }
        c.set({{3, items}, {4, count}, {5, 4}, {6, c.toc(-0x7b0c)}});
        owned<try_modern_qsort4x>(0x10768300, 0x1033b8fc);
        return true;
    }
    void button(Word back, Word cell, Word label, Word colour, Word command, Word record) {
        extra({c.u16(colour), label, command, record});
        invoke<0x107444e0>(back, {manager.base, panel, column + cell, row, 1, 0, cell ? 12u : 1u, cell ? 2u : 3u});
    }
    void team(Word club) {
        const auto name = c.sp() + 0xa4;
        c.set({{4, 0}, {5, name}, {6, 200}, {7, 1}, {8, 1}});
        database(0x100d0940, 0x1033b928, club);
        c.set({{3, text}, {4, pool + 0x26e}, {5, name}});
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            0x1033b938, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        c.set({{3, club}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
        owned<try_modern_human_manager>(0x1014c2e0, 0x1033b950);
        const bool managed = flag(c.r(3));
        button(managed ? 0x1033b994 : 0x1033b9d4, 0, text, managed ? bright : ink, 2005, club);
        // The original checks the range again after formatting and adding
        // the club button, before looking up the related team and division.
        if (flag(database(0x100c7d00, 0x1033b9dc, club))) {
            extra({c.u16(bright), c.u32(c.u32(club + 0x2c) + 0x74) + 12});
            invoke<0x107445a0>(0x1033ba20, {manager.base, panel, column + 1, row, 1, 0, 12, 2});
        } else {
            const auto related = database(0x100c76c0, 0x1033ba2c, c.u32(club + 0x2c));
            button(0x1033ba70, 1, c.u32(club + 0x2c) + 0xa4, bright, 2005, related);
            const auto division = c.u32(club + 0x30);
            button(0x1033bab8, 2, division + 0x14, c.toc(-0x7bf4), 2000, division);
        }
    }
    void list() {
        for (Word i = 0;; ++i) {
            const auto at = keep(17, items + 4 * i);
            keep(14, i);
            c.compare(0, i, count);
            if (i == count) break;
            team(keep(15, c.u32(at)));
            column += 3;
            c.compare(0, column, 3);
            if (column > 3) {
                column = 0;
                keep(21, ++row);
            }
            keep(20, column);
        }
        heap<0x10775170>(0x1033bae4, items);
    }
    void navigation() {
        const auto scroll = invoke<0x1073ef70>(0x1033baf0, {manager.base, 1});
        const auto index = std::int16_t(panel);
        c.set(4, Word(c.i16(manager.base + 0x2c58)) * 0x2c0);
        c.set(6, display());
        c.compare(0, index, -1);
        if (index != -1) {
            const Word offset = Word(index) * 0xbf0;
            c.set({{3, c.r(6) + offset + 4}, {4, scroll}, {5, offset}});
            owned<try_modern_area>(0x107145f0, 0x1033bb1c);
        }
        history(2, Word(index), 0x1033bb30);
        const auto previous = invoke<0x1073eb00>(0x1033bb3c, {manager.base, 0});
        c.set({{3, !std::int8_t(previous)}, {4, 0}});
        owned<try_modern_gui_utils>(0x1074b0a0, 0x1033bb54);
    }
};
inline void buildTeams(State& s, Port* port) {
    TeamList call(s, 0x1033b370, port);
    call.begin();
    call.grid();
    if (call.collect()) {
        call.list();
        call.navigation();
    }
    call.finish<13>(0x1c0, call.c.r(3));
}
} // namespace cm::aot::setup_start

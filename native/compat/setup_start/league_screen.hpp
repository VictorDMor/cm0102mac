#pragma once
#include "leagues.hpp"
#include "area_adapter.hpp"
#include "database_seasons.hpp"
#include "display_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "key_nation_adapter.hpp"

namespace cm::aot::setup_start {
struct LeagueScreen : LeagueCall {
    using LeagueCall::LeagueCall;
    static constexpr Word page = 0x10330000, marked = 0x801, plain = 1;
    Word bright{}, selected{}, normal{}, muted{}, firstOption{}, secondOption{}, limit{};
    Word panel{}, row{}, cursor{};
    LeagueNation nation{};
    bool fixed() const { return c.u8(locked) != 0; }
    void caption(Word back, Word offset) { invoke<0x10727890>(page + back, {text, pool + offset}); }
    void begin() {
        save<15>();
        const auto widths = load(4, -0x4e44), both = load(3, -0x4e48), single = load(5, -0x4e4c);
        bright = load(22, -0x7bd0);
        descriptors = load(25, -0x7b44);
        active = load(26, -0x62b4);
        secondOption = load(18, -0x797c);
        selected = load(27, -0x7bf4);
        firstOption = load(19, -0x6318);
        normal = load(24, -0x7bc8);
        muted = load(29, -0x7bc4);
        text = load(30, -0x7bb8);
        locked = load(21, -0x745c);
        manager.base = load(31, -0x7bb0);
        pool = load(28, -0x4e18);
        push(0xb0);
        const auto columns = c.u32(widths);
        c.set({{10, c.u16(widths + 4)},
               {9, c.u8(widths + 6)},
               {8, c.u32(both)},
               {7, c.u32(both + 4)},
               {6, c.u8(both + 8)},
               {4, c.u32(single)},
               {3, c.u32(single + 4)}});
        const auto last = c.u8(single + 8);
        c.put32(c.sp() + 0x48, columns);
        c.put16(c.sp() + 0x4c, c.r(10));
        c.put8(c.sp() + 0x4e, c.r(9));
        c.put32(c.sp() + 0x5c, c.r(8));
        c.put32(c.sp() + 0x60, c.r(7));
        c.put8(c.sp() + 0x64, c.r(6));
        c.put32(c.sp() + 0x50, c.r(4));
        c.put32(c.sp() + 0x54, c.r(3));
        c.put8(c.sp() + 0x58, last);
        limit = capacity(0x10335598, 20);
        quick = c.toc(-0x743c);
        c.put8(quick, 0);
        invoke<0x10712d00>(0x103355cc, {quick, 0x92490000});
        const auto background = keep(16, invoke<0x10355cf0>(0x103355d0));
        const auto ink = keep(15, invoke<0x10355d30>(0x103355dc, {1}));
        const auto paper = invoke<0x10355d30>(0x103355e8, {0});
        invoke<0x10744250>(0x103355fc, {manager.base, paper, ink, background});
        invoke<0x102a1070>(0x10335608, {4, 0});
        if (fixed())
            caption(0x5620, 0x201);
        else
            caption(0x5630, 0x214);
        invoke<0x107442f0>(0x1033563c, {manager.base, text});
    }
    void grid(Word back, Word left, Word top, Word right, Word bottom, Word cols, Word widths, Word visible,
              Word mode, unsigned reg) {
        c.put32(c.sp() + 0x38, 0);
        c.put32(c.sp() + 0x3c, mode);
        c.put32(c.sp() + 0x40, 0);
        c.put32(c.sp() + 0x44, Word(-1));
        c.set(
            {{3, display()}, {4, left}, {5, top}, {6, right}, {7, bottom}, {8, cols}, {9, widths}, {10, visible}});
        owned<try_modern_display>(0x107198c0, page + back);
        panel = keep(reg, c.r(3));
    }
    // The screen manager takes the last two (labels) or four (buttons)
    // parameters on the guest stack. A button with command zero is inert.
    void cell(Word back, Word col, Word style, Word ink, Word font, Word span, bool header, int command = -1,
              Word payload = 0) {
        c.put32(c.sp() + 0x38, c.u16(ink));
        c.put32(c.sp() + 0x3c, text);
        if (command >= 0) {
            c.put32(c.sp() + 0x40, Word(command));
            c.put32(c.sp() + 0x44, payload);
        }
        const std::initializer_list<Word> args{
            manager.base, panel, col, row, style, header ? Word(c.u16(muted)) : 0, font, span};
        if (command >= 0)
            invoke<0x107444e0>(page + back, args);
        else
            invoke<0x107445a0>(page + back, args);
    }
    struct OptionSite {
        Word textBack, buttonBack;
    };
    void optionPair(bool second) {
        // Each option has separate call sites for read-only and editable
        // controls, then for Yes/No and the current stored value.
        static constexpr OptionSite sites[2][2][2][2] = {
            {{{{0x5898, 0x58d4}, {0x5848, 0x5888}}, {{0x5938, 0x5978}, {0x58ec, 0x5928}}},
             {{{0x5758, 0x5790}, {0x570c, 0x5748}}, {{0x57f0, 0x582c}, {0x57a8, 0x57e0}}}},
            {{{{0x5bc8, 0x5c04}, {0x5b78, 0x5bb8}}, {{0x5c68, 0x5ca8}, {0x5c1c, 0x5c58}}},
             {{{0x5a88, 0x5ac0}, {0x5a3c, 0x5a78}}, {{0x5b20, 0x5b5c}, {0x5ad8, 0x5b10}}}}};
        const Word base = second ? 5 : 0;
        caption(second ? 0x59dc : 0x56ac, second ? 0x240 : 0x225);
        cell(second ? 0x5a18 : 0x56e8, base, plain, normal, 1, 1, true, 0);
        const bool readOnly = fixed();
        for (int no = 0; no < 2; ++no) {
            const bool yes = c.u8(second ? secondOption : firstOption) != 0;
            const auto site = sites[second][readOnly][no][yes];
            caption(site.textBack, no ? 0x23d : 0x239);
            const bool on = yes != bool(no);
            cell(site.buttonBack, base + 1 + 2 * no, on ? marked : plain, on ? selected : muted, 12, 1, true,
                 readOnly ? 0 : (second ? 59 : 57) + no);
        }
    }
    void headings() {
        keep(23, 0);
        if (!c.u8(c.toc(-0x6338))) {
            grid(0x569c, 110, 145, 525, 165, 9, c.sp() + 0x5c, 1, 2, 23);
            optionPair(false);
        }
        if (!std::int16_t(panel)) grid(0x59cc, 110, 145, 525, 165, 9, c.sp() + 0x50, 1, 2, 23);
        optionPair(true);
        keep(18, manager.base + 0x2c58);
        keep(23, manager.base + 0x24);
        grid(0x5cf8, 530, 145, 780, 165, 2, 0, 1, 1, 19);
        caption(0x5d08, 0x255);
        if (fixed())
            cell(0x5d44, 0, 0x30, normal, 44, 1, true);
        else if (c.i32(active) < 15 && std::int32_t(limit) >= 16)
            cell(0x5d9c, 0, 0x30, normal, 12, 1, true, 10);
        else
            cell(0x5dd0, 0, 0x30, normal, 44, 1, true);
        caption(0x5ddc, 0x260);
        if (fixed())
            cell(0x5e18, 1, 0x30, normal, 44, 1, true);
        else if (c.i32(c.toc(-0x62b8)) > 0)
            cell(0x5e6c, 1, 0x30, normal, 12, 1, true, 11);
        else
            cell(0x5ea0, 1, 0x30, normal, 44, 1, true);
    }
    Word descriptor(Word at) const { return descriptors + Word(std::int8_t(c.u8(at))) * stride; }
    void formatName(bool readOnly) {
        auto& s = c.s;
        c.set({{3, text}, {4, pool + 0x26e}, {5, nation.name()}});
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            readOnly ? 0x10335fc0 : 0x103362d0, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void mode(Word back, Word column, bool on, Word ink, int command = -1) {
        cell(back, column, on ? marked : plain, ink, 12, 2, false, command, nation.at);
    }
    void divisions(bool readOnly) {
        const bool enabled = nation.flags(c) != 0;
        const Word back = readOnly ? (enabled ? 0x61f8 : 0x6284) : (enabled ? 0x6508 : 0x65ac);
        c.set({{3, nation.at}, {4, text}, {5, 2000}});
        owned<try_modern_key_nation>(0x10192d60, page + back);
        new_game_hide_conference_toggle(c.s);
        if (!flag(c.r(3))) return;
        const bool on = enabled && (nation.flags(c) & LeagueNation::lower);
        if (readOnly)
            mode(!enabled ? 0x62bc : on ? 0x623c : 0x6270, 6, on, on ? selected : muted);
        else
            mode(!enabled ? 0x65f0 : on ? 0x6558 : 0x6598, 6, on, on ? selected : muted, 56);
    }
    void editableRow() {
        formatName(false);
        if (!c.u32(descriptor(cursor) + 8))
            cell(0x631c, 0, plain, muted, 1, 3, false);
        else {
            const bool on = nation.flags(c) != 0;
            cell(on ? 0x63a8 : 0x6368, 0, plain, on ? bright : normal, 1, 3, false, 12, nation.at);
        }
        if (!c.u32(descriptor(cursor) + 8)) return;
        caption(0x63d0, 0x273);
        const bool play = nation.flags(c) & LeagueNation::playable;
        mode(play ? 0x6418 : 0x6458, 2, play, play ? selected : muted, 13);
        caption(0x6464, 0x27c);
        const bool background = nation.flags(c) & LeagueNation::background;
        mode(background ? 0x64ac : 0x64ec, 4, background, background ? selected : muted, 14);
        divisions(false);
    }
    bool canDemote() {
        if (c.u32(active) == 1) return false;
        c.set(3, nation.at);
        owned<try_modern_setup_start>(0x10341730, 0x10336158);
        return !flag(c.r(3)) && nation.flags(c) != 0;
    }
    void restrictedRow() {
        formatName(true);
        const bool on = nation.flags(c) != 0;
        cell(on ? 0x6030 : 0x5ffc, 0, plain, on ? bright : muted, 1, 3, false);
        caption(0x603c, 0x273);
        const Word flags = nation.flags(c);
        if (flags & LeagueNation::playable)
            mode(0x607c, 2, true, selected);
        else if (flags & LeagueNation::background)
            mode(0x60c4, 2, false, normal, 13);
        else
            mode(0x60f8, 2, false, muted);
        caption(0x6104, 0x27c);
        if (nation.flags(c) & LeagueNation::background)
            mode(0x6140, 4, true, selected);
        else if (canDemote())
            mode(0x61dc, 4, false, normal, 14);
        else
            mode(0x619c, 4, false, muted);
        divisions(true);
    }
    void list() {
        grid(0x5ee8, 110, 170, 780, 535, 7, c.sp() + 0x48, 16, 2, 19);
        row = keep(16, 0);
        c.set(3, 0);
        owned<try_modern_key_nation>(0x10192f30, 0x10335ef8);
        const Word order = c.r(3);
        // Count the complete database before applying the season's row filter.
        c.put32(active, 0);
        for (Word i = 0; i < rows; ++i) {
            const LeagueNation item{keep(5, c.u32(descriptor(order + i)))};
            if (item.at && (item.flags(c) & LeagueNation::playable)) c.put32(active, keep(5, c.u32(active)) + 1);
        }
        ctr(0);
        c.set({{4, order + rows}, {6, rows / 2}});
        keep(20, 0);
        cursor = keep(15, order);
        for (Word i = 0; i < rows; ++i) {
            keep(17, c.u32(descriptor(cursor)));
            database_season_filter_league_row(c.s);
            nation.at = c.r(17);
            if (nation.at) {
                if (fixed())
                    restrictedRow();
                else
                    editableRow();
                row = keep(16, row + 1);
            }
            keep(20, i + 1);
            cursor = keep(15, cursor + 1);
            c.compare(0, i + 1, rows);
        }
    }
    void navigation() {
        const bool restricted = fixed();
        if (restricted) keep(15, !std::int8_t(invoke<0x1073ea20>(0x10336618, {manager.base})));
        const auto previous = invoke<0x1073eb00>(restricted ? 0x10336634 : 0x1033665c, {manager.base, 0});
        c.set(3, !std::int8_t(previous));
        c.set(4, restricted ? c.r(15) : Word(c.u32(active) != 0));
        owned<try_modern_gui_utils>(0x1074b0a0, restricted ? 0x1033664c : 0x10336684);
        const auto scroll = invoke<0x1073ef70>(0x10336690, {manager.base, 0});
        const auto index = std::int16_t(panel);
        c.set(4, Word(c.i16(manager.base + 0x2c58)) * 0x2c0);
        c.set(6, display());
        c.compare(0, index, -1);
        if (index != -1) {
            const Word offset = Word(index) * 0xbf0;
            c.set({{3, c.r(6) + offset + 4}, {4, scroll}, {5, offset}});
            owned<try_modern_area>(0x107145f0, 0x103366bc);
        }
        history(1, Word(index), 0x103366d0);
    }
};
inline void buildLeagues(State& s, Port* port) {
    LeagueScreen call(s, 0x10335500, port);
    call.begin();
    call.headings();
    call.list();
    call.navigation();
    call.finish<15>(0xb0, call.c.r(3));
}
} // namespace cm::aot::setup_start

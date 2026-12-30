#pragma once
#include "leagues.hpp"
#include "compat/gui_utils/choices.hpp"
#include "date_adapter.hpp"
#include "key_nation_adapter.hpp"

namespace cm::aot::setup_start {
// The descriptor contains an ordinal, year and leap flag. The packed date
// occupies five bytes. The temporary Date objects also carry padding.
struct StartDate : LeagueCall {
    using LeagueCall::LeagueCall;
    Word start{}, primary{};

    void copy(Word from) {
        const auto year = c.u16(from + 2);
        const auto leap = c.u8(from + 4);
        c.put16(start + 2, year);
        const auto ordinal = keep(4, Word(c.i16(from)));
        c.put16(start, ordinal);
        c.put8(start + 4, leap);
    }
    Word september(Word offset, Word back) {
        c.set({{3, c.sp() + offset}, {4, 1}, {5, 8}, {6, 2001}, {7, Word(-1)}});
        owned<try_modern_date>(0x107156f0, back);
        return c.r(3);
    }
    bool afterLimit() {
        const Word date = september(0x48, 0x1034e950);
        const auto lo = c.u32(date), hi = c.u32(date + 4);
        c.put32(c.sp() + 0x38, lo);
        const Word year = keep(3, c.u16(start + 2));
        const Word limitYear = keep(4, c.u16(c.sp() + 0x3a));
        c.put32(c.sp() + 0x3c, hi);
        if (limitYear != year) return flag(limitYear < year);
        const auto limit = c.i16(c.sp() + 0x38), current = c.i16(start);
        const Word changed = Word(current) ^ Word(limit);
        carry(changed, 1);
        c.set(3, Word(std::int32_t(changed) >> 1));
        c.set(4, Word(current));
        return flag(current > limit);
    }
    void explicitDate(Word descriptor, Word nation) {
        const Word id = c.u32(c.toc(-0x7a70));
        keep(30, start + 2);
        keep(29, start + 4);
        c.set(5, descriptor);
        copy(descriptor + 0x2c);
        const auto continent = c.u32(c.u32(nation + 0x74) + 8);
        c.compare(0, std::int32_t(continent), std::int32_t(id));
        if (continent != id) return;
        const auto year = c.u16(start + 2);
        c.compare_logical(0, year, 2001);
        if (year != 2001 || !afterLimit()) return;
        // The explicit European choice alone is capped on 1 September
        // 2001. The second constructor writes a different stack object.
        september(0x40, 0x1034e9c4);
        const Word saved = c.r(4);
        copy(c.sp() + 0x40);
        c.set(4, saved);
    }
    Word select() {
        save<32>();
        spill(31);
        descriptors = load(4, -0x7b44);
        spill(30);
        primary = c.toc(-0x64c4);
        spill(29);
        start = load(31, -0x7a9c);
        push(0x60);
        const Word wanted = keep(5, c.u32(primary));
        // Unlike the menu, this scan uses database order. Only a null
        // primary falls back. An unknown non-null pointer leaves the date alone.
        for (Word i = 0; i < rows; ++i) {
            ctr(rows - i);
            c.set(6, i);
            const Word descriptor = descriptors + i * stride;
            const Word nation = keep(7, c.u32(descriptor));
            if (!present(nation)) continue;
            if (nation == wanted) {
                explicitDate(descriptor, nation);
                return 1;
            }
            if (!present(wanted) && test(LeagueNation{nation}.flags(c) & LeagueNation::playable)) {
                c.set(5, descriptor);
                copy(descriptor + 0x2c);
                return 1;
            }
        }
        c.set(6, rows);
        ctr(0);
        return 0;
    }
};
inline void selectStartDate(State& s, Port* port) {
    StartDate call(s, 0x1034e8a0, port);
    call.restore<29>(0x60, call.select());
}

struct SeasonScreen : LeagueCall {
    using LeagueCall::LeagueCall;
    using Choice = gui_utils::Choice;
    static constexpr Word frame = 0x1ca0;
    Word primary{}, destructor{};
    Word choices() const { return c.sp() + 0x48; }
    template <Word target> void storage(Word back) {
        auto& s = c.s;
        service<target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    void begin() {
        save<20>();
        destructor = load(29, -0x7a5c);
        primary = load(26, -0x64c4);
        descriptors = load(27, -0x7b44);
        active = load(28, -0x62b4);
        text = load(23, -0x7bb8);
        manager.base = load(30, -0x7bb0);
        pool = load(31, -0x4e18);
        const Word constructor = c.toc(-0x7a58);
        push(frame);
        c.set({{3, choices()}, {4, constructor}, {5, destructor}, {6, Choice::bytes}, {7, rows}});
        storage<0x10773320>(0x103373e4);
        invoke<0x10712d00>(0x103373e8);
        const Word background = keep(21, invoke<0x10355cf0>(0x103373ec));
        const Word ink = keep(20, invoke<0x10355d30>(0x103373f8, {1}));
        const Word paper = invoke<0x10355d30>(0x10337404, {0});
        invoke<0x10744250>(0x10337418, {manager.base, paper, ink, background});
        invoke<0x102a1070>(0x10337424, {4, 0});
        invoke<0x10727890>(0x10337430, {text, pool + 0x287});
        invoke<0x107442f0>(0x1033743c, {manager.base, text});
    }
    void caption(Choice choice, Word nation, Word descriptor) {
        auto& s = c.s;
        const bool split = c.u8(descriptor + 0x18) != 0;
        const Word year = c.u16(descriptor + 0x2e);
        c.set({{3, choice.label()}, {4, pool + (split ? 0x29b : 0x2a8)}, {5, nation + 0xe1}, {6, year}});
        if (split) {
            // Preserve the original varargs, including the full next
            // year and the century quotient in r8 and r9.
            c.set({{6, year % 100}, {7, (year + 1) % 10}, {8, year + 1}, {9, year / 100}});
            carry(high(0x66666667, year + 1), 2);
        }
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            split ? 0x103374ec : 0x1033750c, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void menu() {
        c.set(3, 1);
        owned<try_modern_key_nation>(0x10192f30, 0x10337444);
        const auto order = keep(20, c.r(3));
        Word used = keep(24, 0);
        keep(23, 0);
        keep(25, 0);
        for (Word i = 0; i < rows; ++i) {
            const auto descriptor = keep(4, descriptors + Word(std::int8_t(c.u8(order + i))) * stride);
            const auto nation = keep(21, c.u32(descriptor));
            if (nation && (LeagueNation{nation}.flags(c) & LeagueNation::playable)) {
                const Choice choice{choices() + used * Choice::bytes};
                caption(choice, nation, descriptor);
                keep(4, choice.at);
                const auto current = c.u32(primary);
                c.put32(choice.actionSlot(), 15);
                c.put32(choice.at + 0xd0, nation);
                if (nation == current) keep(22, used);
                ++used;
                keep(25, used * Choice::bytes);
                keep(24, used);
            }
            keep(23, i + 1);
            keep(20, order + i + 1);
        }
        const auto count = c.i32(active);
        c.compare(0, count, 12);
        const bool wide = count > 12;
        c.put32(c.sp() + 0x38, choices());
        // With no matching country the original never initializes r22.
        // slw uses the low six bits, with shifts 32 through 63 yielding zero.
        c.put32(c.sp() + 0x3c, Word(shift_left<4>(1, c.r(22) & 63)));
        c.put32(c.sp() + 0x40, 1);
        c.set({{3, 110},
               {4, 145},
               {5, 780},
               {6, 535},
               {7, wide ? 3u : 2u},
               {8, wide ? 7u : 6u},
               {9, 3},
               {10, c.u32(active)}});
        owned<try_modern_gui_utils>(0x1074a650, wide ? 0x103375d0 : 0x10337590);
        const Word first = invoke<0x1073eb00>(0x103375dc, {manager.base, 0});
        c.set({{3, std::int8_t(first) == 0}, {4, 1}});
        owned<try_modern_gui_utils>(0x1074b0a0, 0x103375f4);
        c.set({{3, choices()}, {4, destructor}, {5, Choice::bytes}, {6, rows}});
        storage<0x10773420>(0x10337608);
        finish<20>(frame, c.r(3));
    }
};
inline void buildSeasons(State& s, Port* port) {
    SeasonScreen call(s, 0x103373a0, port);
    call.begin();
    call.menu();
}

struct SeasonEvents : LeagueCall {
    using LeagueCall::LeagueCall;
    Word run() {
        save<32>();
        spill(31);
        manager.base = load(4, -0x7bb0);
        spill(30);
        message = load(30, -0x7ba8);
        spill(29);
        const Word event = keep(29, c.r(3));
        pool = load(31, -0x4e18);
        push(0x70);
        const auto index = std::int16_t(event);
        const Word screen = keep(5, display());
        const Word control = screen + 0xba864 + Word(index) * 0x17c;
        const int id = index == -1 ? 0 : std::int16_t(c.u32(control + 8));
        const int action = id ? id : c.i16(manager.fallback());
        if (action == 15) {
            c.compare(0, index, -1);
            const Word nation = index == -1 ? 0 : c.u32(control + 0x48);
            c.put32(load(4, -0x64c4), nation);
            return Word(-11);
        }
        if (action == -3) return createWorld(0x10337728, 0x7be);
        const auto menu = invoke<0x102a54b0>(0x1033780c, {event});
        c.compare(0, std::int32_t(menu), 0);
        if (menu) return menu;
        const auto result = invoke<0x102a83a0>(0x10337820, {event});
        carry(result | (0 - result), 31);
        return result;
    }
};
inline void handleSeasonEvent(State& s, Port* port) {
    SeasonEvents call(s, 0x10337620, port);
    call.restore<29>(0x70, call.run());
}
} // namespace cm::aot::setup_start

#pragma once
#include "compat/national_transfer_rules/news.hpp"
#include "database_adapter.hpp"

namespace cm::aot::national_transfer_rules {
// Callers pass a news item, a signed detail flag and a linked-text
// destination. Each wording owns a separate format in the source pool.
struct Description : Call {
    using Call::Call;
    Word rules{}, item{}, detailed{}, output{}, text{}, countries{}, formats{};
    Word event{}, index{}, nation{};

    Word field(Word number, Word back) {
        c.set({{3, item}, {4, number}});
        owned<try_modern_news>(0x102cb570, back);
        return c.r(3);
    }
    void common(Word back) {
        c.set({{3, rules}, {4, item}, {5, detailed}, {6, output}});
        owned<try_modern_transfer_rule_base>(0x105c55e0, back);
    }
    bool is(Word value, Int expected) {
        c.compare(0, Int(value), expected);
        return Int(value) == expected;
    }
    bool standardKind() {
        return !flag(event) || is(event, 1) || is(event, 2);
    }
    void country(Word buffer, Word form, Word back, unsigned saved = 0) {
        const Word offset = keep(saved ? saved : 0, nation * 296);
        const Word table = keep(saved ? 0 : 3, c.u32(countries));
        c.set({{3, table + offset}, {4, buffer}, {5, 100}, {6, form}});
        external(0x10168a00, back);
    }
    void format(Word buffer, Word offset, Word back, bool twice = false) {
        c.set({{3, text}, {4, formats + offset}, {5, 100}, {6, 100}});
        if (twice) c.set({{7, 100}, {8, 100}, {9, buffer}, {10, buffer}});
        else c.set(7, buffer);
        owned<try_modern_localization_format>(0x10727890, back);
    }
    void copy(Word back) {
        c.set({{3, output}, {4, text}});
        owned<try_modern_linked_text>(0x1074b830, back);
    }
    void link(Word buffer, Word back, unsigned saved = 0) {
        copy(back);
        const Word offset = saved ? c.r(saved) : keep(0, nation * 296);
        const Word table = keep(saved ? 0 : 3, c.u32(countries));
        c.set(3, table + offset);
        const Word lookup = back + (saved ? 12 : 16);
        owned<try_modern_database>(0x100c76c0, lookup);
        c.set({{6, c.r(3)}, {3, output}, {4, buffer}, {5, 0x7d5}});
        owned<try_modern_linked_text>(0x1074bab0, lookup + 20);
    }

    void argentine() {
        if (!is(event, 3) || !is(index, 1) || !flag(detailed)) return common(0x105bdbe8);
        const Word buffer = c.sp() + 0x38;
        const Word table = load(5, -0x7b98);
        const Word offset = keep(0, nation * 296);
        c.set(4, buffer);
        c.set(3, c.u32(table) + offset);
        c.set({{5, 100}, {6, 2}});
        external(0x10168a00, 0x105bdba8);
        formats = load(4, -0x4368);
        format(buffer, 0x27, 0x105bdbc4);
        copy(0x105bdbd0);
    }

    struct Phrase {
        Word buffer, offset, nameBack;
    };
    void phrase(Phrase wording, Word form, bool twice = false) {
        const Word buffer = c.sp() + wording.buffer;
        country(buffer, form, wording.nameBack);
        format(buffer, wording.offset, wording.nameBack + (twice ? 36 : 24), twice);
    }
    template<Region r> void plain() {
        constexpr bool be = r == belgium;
        if (is(event, 3)) {
            phrase(be ? Phrase{0x3bc, 0x25, 0x105be40c} : Phrase{0x290, 0xee, 0x105c0b6c}, 2);
            return copy(be ? 0x105be430 : 0x105c0b90);
        }
        if (!standardKind()) return;

        static constexpr Phrase belgian[][3] = {
            {{0x358, 0x75, 0x105be460}, {0x2f4, 0xf8, 0x105be4ac}, {0x290, 0x149, 0x105be4ec}},
            {{0x22c, 0x199, 0x105be540}, {0x1c8, 0x1ef, 0x105be580}, {0x164, 0x247, 0x105be5c0}},
            {{0x100, 0x295, 0x105be614}, {0x9c, 0x2ef, 0x105be654}, {0x38, 0x2ef, 0x105be694}}};
        static constexpr Phrase german[][2] = {
            {{0x22c, 0x13e, 0x105c0bc0}, {0x1c8, 0x1c1, 0x105c0c0c}},
            {{0x164, 0x212, 0x105c0c60}, {0x100, 0x268, 0x105c0ca0}},
            {{0x9c, 0x2c0, 0x105c0cf4}, {0x38, 0x31a, 0x105c0d34}}};
        static constexpr Word belgianCopy[]{0x105be510, 0x105be5e4, 0x105be6b8};
        static constexpr Word germanCopy[]{0x105c0c30, 0x105c0cc4, 0x105c0d58};
        if (!flag(index) || is(index, 1) || (be && is(index, 2))) {
            const auto wording = be ? belgian[event][index] : german[event][index];
            phrase(wording, event && !index ? 14 : 2, !event && !index);
        }
        // An unexpected window number still copies the existing text.
        copy(be ? belgianCopy[event] : germanCopy[event]);
    }
    void french() {
        if (!is(event, 3) && !standardKind()) return;
        static constexpr Word formatsByEvent[][2] = {{0x11d, 0x19d}, {0x1ec, 0x249}, {0x296, 0x2f5}, {0x74, 0xc4}};
        static constexpr Word nameBack[]{0x105c0000, 0x105c00b8, 0x105c0170, 0x105bff48};
        static constexpr Word copyBack[]{0x105c0064, 0x105c011c, 0x105c01d4, 0x105bffac};
        if (!flag(index) || is(index, 2))
            phrase({0x38, formatsByEvent[event][index == 2], nameBack[event] + (index ? 64u : 0u)}, 2);
        link(c.sp() + 0x38, copyBack[event]);
    }
    void italian() {
        const Word buffer = c.sp() + 0x38;
        country(buffer, 2, 0x105c1b44, 28);
        if (is(event, 3)) {
            format(buffer, 0x1b1, 0x105c1b64);
            return link(buffer, 0x105c1b70, 28);
        }
        if (!standardKind()) return;
        static constexpr Word wording[][2] = {{0x201, 0x250}, {0x2a5, 0x2f3}, {0x346, 0x398}};
        static constexpr Word copyBack[]{0x105c1be4, 0x105c1c58, 0x105c1ccc};
        c.compare(0, Int(index), 2);
        const bool last = Int(index) >= 2;
        format(buffer, wording[event][last], copyBack[event] - (last ? 12 : 40));
        link(buffer, copyBack[event], 28);
    }
    void norwegian() {
        if (!standardKind()) return common(0x105c2a20);
        static constexpr Phrase forms[] = {{0x100, 0x72, 0x105c28ec}, {0x9c, 0x113, 0x105c2958}, {0x38, 0x18f, 0x105c29c4}};
        const auto wording = forms[event];
        const Word buffer = c.sp() + wording.buffer;
        country(buffer, event == 2 ? 14 : 2, wording.nameBack, 27);
        format(buffer, wording.offset, wording.nameBack + 24);
        link(buffer, wording.nameBack + 36, 27);
    }
};

template<Region r> void describe(State& s, Port* port) {
    constexpr bool ar = r == argentina, no = r == norway, fr = r == france, de = r == germany;
    constexpr unsigned first = ar ? 25 : no ? 24 : fr ? 22 : 23;
    constexpr Word frame = ar ? 0xc0 : no ? 0x190 : r == belgium ? 0x450 : de ? 0x320 : 0xd0;
    constexpr unsigned output = ar || r == belgium ? 28 : fr ? 27 : de ? 29 : no ? 31 : 25;
    const Word fields = s.pc + (ar ? 0x30 : 0x38);
    Description f(s, s.pc, port);
    auto& c = f.c;
    f.save<first>();
    f.item = f.keep(first + 1, c.r(4));
    f.rules = f.keep(first, c.r(3));
    f.text = f.load(ar ? 31 : fr || no ? 28 : de ? 30 : 29, -0x7bb8);
    f.detailed = f.keep(r == italy ? 28 : first + 2, c.r(5));
    if constexpr (!ar) f.countries = f.load(de ? 28 : fr || no ? 29 : 30, -0x7b98);
    f.output = f.keep(output, c.r(6));
    if constexpr (!ar) f.formats = f.load(fr || no ? 30 : 31, calendar(r).source);
    c.set({{3, f.item}, {4, 1}});
    f.push(frame);
    f.event = f.keep(ar ? 30 : fr ? 26 : 27, std::int8_t(f.field(1, fields)));
    if constexpr (!no) f.index = f.keep(ar ? 29 : fr ? 25 : 26, std::int8_t(f.field(2, fields + 16)));
    f.nation = f.field(5, fields + (no ? 16 : 32));
    if constexpr (ar) f.argentine();
    else {
        const bool full = f.flag(f.detailed);
        if constexpr (fr) c.set(31, f.nation);
        if (!full) f.common(fields + (no ? 0x2c : fr ? 0x40 : 0x3c));
        else if constexpr (de || r == belgium) f.plain<r>();
        else if constexpr (fr) f.french();
        else if constexpr (r == italy) f.italian();
        else if constexpr (no) f.norwegian();
    }
    f.finish<first>(frame, c.r(3));
}
} // namespace cm::aot::national_transfer_rules

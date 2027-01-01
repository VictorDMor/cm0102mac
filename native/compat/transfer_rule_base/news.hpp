#pragma once
#include "windows.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "news_adapter.hpp"
#include <array>

namespace cm::aot::transfer_rule_base {
inline void announce(State& s, Port* port) {
    Call f(s, 0x105c54b0, port);
    auto& c = f.c;
    f.save<26>();
    const Window window{f.keep(27, c.r(4))};
    const Word manager = f.load(31, -0x7bf0);
    const Rules rules{f.keep(26, c.r(3))};
    const Word kind = f.keep(28, c.r(5));
    f.push(0x140);
    const Word opens = c.sp() + 0x38, item = c.sp() + 0x40;
    const Word day = f.keep(4, c.u8(window.startDay()));
    c.set(3, opens);
    const Word month = f.keep(0, c.u8(window.startMonth()));
    const Word weekday = f.keep(7, c.u8(window.startWeekday()));
    c.set({{4, Word(std::int8_t(day))}, {5, Word(std::int8_t(month))}, {7, Word(std::int8_t(weekday))}});
    f.owned<try_modern_date>(0x107156f0, 0x105c54f0);
    const Word ordinal = f.keep(30, c.i16(opens));
    c.set(3, item);
    const Word year = f.keep(29, c.u16(opens + 2));
    c.set({{4, 0xfb2}, {5, 0}});
    f.owned<try_modern_news>(0x102bdf90, 0x105c5508);
    const auto number = [&](Word index, Word value, Word back) {
        c.set({{3, item}, {4, index}, {5, value}});
        f.owned<try_modern_news>(0x102cb4b0, back);
    };
    number(0, c.i8(rules.region()), 0x105c551c);
    number(1, std::int8_t(kind), 0x105c552c);
    number(2, c.i8(window.base + 1), 0x105c5540);
    number(3, ordinal, 0x105c5550);
    number(4, year, 0x105c5560);
    const Word nation = f.keep(3, c.u32(rules.nation()));
    number(5, f.present(nation) ? c.u32(nation + 104) : Word(-1), 0x105c5584);

    // Select recipients after building the message. A national rule
    // takes precedence even if its continent is populated too.
    const auto send = [&](Word service, Word back) {
        c.set({{3, c.u32(manager)}, {4, item}});
        f.owned<try_modern_news>(service, back);
    };
    if (f.present(f.keep(5, c.u32(rules.nation())))) send(0x102cc5b0, 0x105c559c);
    else if (f.present(f.keep(5, c.u32(rules.continent())))) send(0x102cc730, 0x105c55b8);
    else send(0x102cc8e0, 0x105c55c8);
    f.finish<26>(0x140, c.r(3));
}

// Each kind has a long form with a country name and a short form.
// The stack buffers and return addresses are part of the formatter ABI.
struct Wording {
    Word full, brief, buffer, nameBack, fullBack, briefBack;
};
inline constexpr std::array wording{
    Wording{0, 0x140, 0x164, 0x105c5650, 0x105c5668, 0x105c5770},
    Wording{0x50, 0x152, 0x100, 0x105c569c, 0x105c56b4, 0x105c5794},
    Wording{0x9e, 0x16a, 0x9c, 0x105c56e8, 0x105c5700, 0x105c57b8},
    Wording{0xf0, 0x188, 0x38, 0x105c5734, 0x105c574c, 0x105c57dc},
};

inline void describe(State& s, Port* port) {
    Call f(s, 0x105c55e0, port);
    auto& c = f.c;
    f.save<26>();
    const Word item = f.keep(26, c.r(4));
    const Word formats = f.load(29, -0x4330);
    const Word text = f.load(30, -0x7bb8);
    const Word detailed = f.keep(28, c.r(5));
    const Word nations = f.load(31, -0x7b98);
    const Word output = f.keep(27, c.r(6));
    c.set({{3, item}, {4, 1}});
    f.push(0x1e0);
    f.owned<try_modern_news>(0x102cb570, 0x105c5614);
    const bool full = f.flag(detailed);
    const Word kind = f.keep(28, std::int8_t(c.r(3)));
    if (full) {
        c.set({{3, item}, {4, 5}});
        f.owned<try_modern_news>(0x102cb570, 0x105c562c);
    }
    // Even an unknown kind has consumed the requested news fields.
    // Values outside the table leave the comparison with kind 3.
    if (f.flag(kind)) c.compare(0, Int(kind), kind < wording.size() ? Int(kind) : 3);
    if (kind < wording.size()) {
        const Wording& form = wording[kind];
        const Word back = full ? form.fullBack : form.briefBack;
        if (full) {
            const Word name = c.sp() + form.buffer;
            const Word offset = f.keep(0, c.r(3) * 296);
            const Word table = f.keep(3, c.u32(nations));
            c.set({{3, table + offset}, {4, name}, {5, 100}, {6, 2}});
            f.external(0x10168a00, form.nameBack);
            c.set({{5, 100}, {6, 100}, {7, name}});
        }
        c.set({{3, text}, {4, formats + (full ? form.full : form.brief)}});
        f.owned<try_modern_localization_format>(0x10727890, back);
        c.set({{3, output}, {4, text}});
        f.owned<try_modern_linked_text>(0x1074b830, back + 12);
    }
    f.finish<26>(0x1e0, c.r(3));
}
} // namespace cm::aot::transfer_rule_base

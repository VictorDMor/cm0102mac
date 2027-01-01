#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "compat/transfer_rule_base/news.hpp"

namespace cm::aot::national_transfer_rules {
using transfer_rule_base::Window;

template<Region r> void announce(State& s, Port* port) {
    constexpr bool french = r == france;
    constexpr unsigned first = french ? 26 : 27;
    const Word built = s.pc + (french ? 0x4c : r == norway ? 0x48 : 0x54);
    Call f(s, s.pc, port);
    auto& c = f.c;
    f.save<first>();
    Word nation{};
    if constexpr (french) nation = f.load(31, -0x7a00);
    const Rules rules{f.keep(first, c.r(3))};
    const Window window{f.keep(first + 1, c.r(4))};
    const Word kind = f.keep(first + 2, c.r(5));
    const auto finalNotice = [&] {
        const Int value = std::int8_t(kind);
        c.set(0, value);
        c.compare(0, value, 3);
        return value == 3;
    };
    bool skip{};
    f.save_link();
    if constexpr (r == norway) skip = finalNotice();
    f.allocate_frame(0x140);
    if constexpr (r != norway) {
        const Word index = f.keep(0, c.u8(window.base + 1));
        if constexpr (french) {
            c.compare(0, index, 1);
            skip = index == 1;
        } else if constexpr (r == italy) {
            c.compare(0, index, 2);
            skip = index == 2 && finalNotice();
        } else skip = f.flag(index) && finalNotice();
    }
    if (skip) return f.finish<first>(0x140, c.r(3));
    const Word opens = c.sp() + 0x38, item = c.sp() + 0x40;
    const Word day = f.keep(4, c.u8(window.startDay()));
    c.set(3, opens);
    const Word month = f.keep(0, c.u8(window.startMonth()));
    const Word weekday = f.keep(7, c.u8(window.startWeekday()));
    c.set({{4, std::int8_t(day)}, {5, std::int8_t(month)}, {7, std::int8_t(weekday)}});
    f.owned<try_modern_date>(0x107156f0, built);
    const Word ordinal = f.keep(first + 4, c.i16(opens));
    c.set(3, item);
    const Word year = f.keep(first + 3, c.u16(opens + 2));
    c.set({{4, 0xfb2}, {5, 0}});
    f.owned<try_modern_news>(0x102bdf90, built + 0x18);
    const auto number = [&](Word field, Word value, Word offset) {
        c.set({{3, item}, {4, field}, {5, value}});
        f.owned<try_modern_news>(0x102cb4b0, built + offset);
    };
    number(0, c.i8(rules.region()), 0x2c);
    number(1, std::int8_t(kind), 0x3c);
    number(2, c.i8(window.base + 1), 0x50);
    number(3, ordinal, 0x60);
    number(4, year, 0x70);

    // The country in the text and the country receiving it can come from
    // different sources. France also repeats the ID read after field five.
    if constexpr (french) {
        number(5, c.u32(nation), 0x80);
        const Word id = f.keep(0, c.u32(nation));
        c.set(4, item);
        const Word countries = f.load(3, -0x7b98);
        const Word manager = f.load(6, -0x7bf0);
        const Word offset = f.keep(0, id * 296);
        const Word table = f.keep(5, c.u32(countries));
        c.set(3, c.u32(manager));
        c.set(5, table + offset);
        f.owned<try_modern_news>(0x102cc5b0, built + 0xa4);
    } else {
        constexpr bool named = r == belgium || r == germany;
        if constexpr (named) nation = f.load(5, r == belgium ? -0x7510 : -0x7af4);
        else nation = f.keep(5, c.u32(rules.nation()));
        c.set({{3, item}, {4, 5}});
        number(5, c.u32(nation + (named ? 0 : 104)), 0x84);
        const Word manager = f.load(3, -0x7bf0);
        c.set(4, item);
        c.set(5, c.u32(rules.nation()));
        c.set(3, c.u32(manager));
        f.owned<try_modern_news>(0x102cc5b0, built + 0x98);
    }
    f.finish<first>(0x140, c.r(3));
}
} // namespace cm::aot::national_transfer_rules

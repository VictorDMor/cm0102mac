#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "compat/runtime/source_alert.hpp"

namespace cm::aot::national_transfer_rules {
// Month is zero based. A weekday of -1 means the day is fixed.
// Entries alternate between opening and closing, even where successive
// windows have the same starting date. They remain separate records.
struct Boundary {
    Int weekday;
    Word day, month;
};

struct Calendar {
    Int source;
    Word line, format;
    unsigned count;
    Boundary dates[6];
    // Guest destination of each fresh load of the array pointer.
    unsigned pointers[6];
};

consteval Calendar calendar(Region r) {
    if (r == argentina) return {-0x4368, 80, 20, 2,
        {{0, 24, 6}, {3, 6, 7}, {0, 14, 11}, {3, 4, 2}}, {12, 8, 6, 4}};
    if (r == australia) return {-0x4148, 81, 20, 1, {{6, 11, 5}, {-1, 17, 3}}, {10, 5}};
    if (r == belgium) return {-0x4364, 83, 18, 3,
        {{-1, 1, 5}, {-1, 30, 5}, {-1, 1, 5}, {-1, 31, 11}, {-1, 1, 5}, {-1, 31, 2}}, {6, 6, 5, 5, 3, 3}};
    if (r == brazil) return {-0x4360, 80, 17, 1, {{3, 11, 11}, {5, 8, 10}}, {10, 5}};
    if (r == croatia) return {-0x4144, 78, 18, 1, {{-1, 1, 5}, {-1, 30, 2}}, {8, 4}};
    if (r == england) return {-0x435c, 79, 18, 1, {{1, 2, 5}, {4, 26, 2}}, {9, 4}};
    if (r == finland) return {-0x4140, 80, 18, 1, {{-1, 16, 10}, {-1, 15, 7}}, {10, 4}};
    if (r == france) return {-0x4358, 79, 17, 3,
        {{6, 30, 4}, {3, 31, 7}, {4, 1, 8}, {4, 20, 11}, {5, 21, 11}, {4, 10, 0}}, {12, 12, 9, 8, 6, 3}};
    if (r == germany) return {-0x4354, 77, 18, 2,
        {{-1, 1, 6}, {-1, 15, 7}, {-1, 1, 6}, {-1, 15, 0}}, {3, 3, 3, 3}};
    if (r == greece) return {-0x413c, 81, 17, 2,
        {{0, 22, 4}, {6, 29, 7}, {-1, 1, 0}, {-1, 20, 0}}, {12, 7, 3, 3}};
    if (r == holland) return {-0x4350, 82, 18, 1, {{6, 8, 5}, {5, 4, 3}}, {10, 4}};
    if (r == ireland) return {-0x4138, 78, 18, 1, {{-1, 10, 4}, {-1, 31, 0}}, {9, 3}};
    if (r == italy) return {-0x434c, 82, 16, 3,
        {{-1, 1, 6}, {4, 27, 9}, {-1, 2, 0}, {-1, 31, 0}, {-1, 1, 6}, {-1, 30, 3}}, {9, 9, 5, 5, 4, 4}};
    if (r == japan) return {-0x4348, 77, 16, 2,
        {{6, 12, 11}, {-1, 4, 4}, {6, 30, 4}, {-1, 29, 9}}, {28, 5, 5, 4}};
    if (r == northernIreland) return {-0x4134, 78, 27, 1, {{6, 6, 4}, {-1, 20, 2}}, {10, 5}};
    if (r == norway) return {-0x4344, 81, 17, 1, {{-1, 1, 8}, {-1, 31, 7}}, {9, 4}};
    if (r == poland) return {-0x4130, 81, 17, 1, {{-1, 1, 6}, {-1, 20, 1}}, {8, 3}};
    if (r == portugal) return {-0x4340, 79, 19, 2,
        {{-1, 1, 5}, {-1, 1, 8}, {-1, 15, 11}, {-1, 15, 0}}, {10, 5, 3, 3}};
    if (r == russia) return {-0x412c, 77, 17, 2,
        {{-1, 15, 11}, {4, 24, 2}, {2, 28, 5}, {-1, 4, 7}}, {28, 8, 5, 3}};
    if (r == scotland) return {-0x433c, 80, 19, 1, {{6, 30, 4}, {4, 30, 2}}, {9, 3}};
    if (r == spain) return {-0x4334, 84, 16, 2,
        {{3, 17, 5}, {4, 20, 7}, {-1, 15, 11}, {-1, 31, 0}}, {28, 9, 6, 3}};
    if (r == turkey) return {-0x4128, 82, 17, 1, {{-1, 1, 5}, {-1, 31, 0}}, {8, 3}};
    if (r == usa) return {-0x42e4, 84, 14, 1, {{3, 7, 0}, {-1, 15, 7}}, {9, 4}};
    if (r == wales) return {-0x4124, 78, 16, 1, {{0, 7, 4}, {-1, 20, 2}}, {10, 5}};
    throw "No transfer window";
}

// The compiler materialized the dates while writing the first record.
// Keep the partial argument state at each byte in case the array crosses
// the end of a mapped range. Later records only reload their destination.
template<Region r> void firstOpening(guest::Cpu& c, Word array) {
    constexpr Calendar season = calendar(r);
    constexpr auto a = season.dates[0], b = season.dates[1], d = season.dates[2], e = season.dates[3];
    constexpr unsigned id = r == france ? 27 : r == italy ? 29 :
                            r == argentina || r == belgium || r == greece ? 11 :
                            season.pointers[0] == 28 ? 12 : r == germany ? 9 : season.pointers[0] - 1;
    c.set({{id, r.id}, {r == france || r == italy ? id + 1 : id - 1, 0}});
    c.put8(array, r.id);

    if constexpr (r == france || r == spain) c.set({{3, a.weekday}, {0, a.day}, {r == france ? 29u : 9u, a.month}});
    else if constexpr (r == italy) c.set({{12, a.weekday}, {11, a.day}, {10, a.month}});
    else if constexpr (r == russia) c.set({{10, a.weekday}, {0, a.day}, {8, a.month}});
    else if constexpr (r == japan) c.set({{10, a.weekday}, {9, a.day}, {5, a.month}});
    else if constexpr (r == argentina) c.set({{8, a.day}, {9, a.month}, {7, b.weekday}});
    else if constexpr (r == greece) c.set({{9, a.day}, {7, a.month}, {8, 1}});
    else if constexpr (r == australia) c.set({{0, a.weekday}, {7, a.day}, {6, a.month}});
    else if constexpr (r == brazil) c.set({{7, a.weekday}, {6, a.day}, {5, 1}});
    else if constexpr (r == northernIreland || r == wales) c.set({{7, a.day}, {6, a.month}, {5, 1}});
    else if constexpr (r == croatia) c.set({{5, a.weekday}, {4, a.day}, {3, b.day}});
    else if constexpr (r == usa) c.set({{6, a.weekday}, {5, a.day}, {4, 1}});
    else c.set({{id - 2, a.weekday}, {id - 3, a.day}, {id - 4, a.month}});
    c.put8(array + 1, 0);

    if constexpr (r == argentina) c.set({{6, b.month}, {5, d.day}, {4, d.month}});
    else if constexpr (r == australia) c.set({{5, 1}, {4, b.weekday}, {3, b.day}});
    else if constexpr (r == belgium) c.set({{5, b.day}, {4, e.day}, {3, e.month}});
    else if constexpr (r == brazil) c.set({{4, b.weekday}, {3, b.day}, {0, b.month}});
    else if constexpr (r == croatia) c.set(0, b.month);
    else if constexpr (r == england) c.set({{3, b.weekday}, {0, b.day}});
    else if constexpr (r == finland || r == holland) c.set({{4, 1}, {3, b.day}, {0, b.month}});
    else if constexpr (r == france) c.set({{30, 1}, {11, b.weekday}, {10, b.day}});
    else if constexpr (r == germany) c.set({{4, b.day}, {0, b.month}});
    else if constexpr (r == greece) c.set({{6, b.weekday}, {5, b.day}, {3, b.month}});
    else if constexpr (r == ireland) c.set({{3, 1}, {0, b.day}});
    else if constexpr (r == italy) c.set({{8, b.weekday}, {7, b.day}, {5, b.month}});
    else if constexpr (r == japan) c.set({{8, 1}, {7, b.weekday}, {6, b.day}});
    else if constexpr (r == northernIreland || r == wales) c.set({{4, b.weekday}, {3, b.day}, {0, b.month}});
    else if constexpr (r == norway) c.set({{3, b.day}, {0, b.month}});
    else if constexpr (r == poland || r == turkey) c.set(0, b.day);
    else if constexpr (r == portugal) c.set({{3, b.month}, {4, d.day}, {0, d.month}});
    else if constexpr (r == russia) c.set({{9, 1}, {7, b.weekday}, {5, b.day}});
    else if constexpr (r == scotland) c.set({{3, 1}, {0, b.month}});
    else if constexpr (r == spain) c.set({{10, 1}, {8, b.weekday}, {7, b.day}});
    else if constexpr (r == usa) c.set({{3, b.weekday}, {0, b.day}});
    c.put8(array + 2, a.weekday);

    if constexpr (r == argentina) c.set({{3, e.day}, {0, e.month}});
    if constexpr (r == australia) c.set(0, b.month);
    if constexpr (r == belgium) c.set(0, season.dates[5].month);
    if constexpr (r == france) c.set({{9, b.month}, {8, d.month}, {6, e.day}});
    if constexpr (r == greece) c.set({{4, d.weekday}, {0, e.day}});
    if constexpr (r == italy) c.set({{6, d.day}, {4, e.day}, {3, season.dates[5].day}});
    if constexpr (r == japan) c.set({{4, d.day}, {3, e.day}, {0, e.month}});
    if constexpr (r == russia) c.set({{6, d.weekday}, {4, d.day}, {3, d.month}});
    if constexpr (r == spain) c.set({{6, b.month}, {5, d.weekday}, {4, d.day}});
    c.put8(array + 3, a.day);

    if constexpr (r == france) c.set({{7, e.month}, {5, 2}, {4, season.dates[4].weekday}});
    if constexpr (r == italy) c.set(0, season.dates[5].month);
    if constexpr (r == russia) c.set(0, e.month);
    if constexpr (r == spain) c.set({{3, d.month}, {0, e.day}});
    c.put8(array + 4, a.month);
    if constexpr (r == france) c.set({{3, season.dates[4].day}, {0, season.dates[5].day}});
    c.put8(array + 5, 1);
}

template<Region r> void initialize(State& s, Port* port) {
    constexpr Calendar season = calendar(r);
    constexpr bool wide = r == japan || r == russia || r == spain;
    constexpr Word frame = r == france ? 0x80 : 0x70;
    constexpr Word afterAllocation = r.initialize + (r == france ? 0x34 : wide ? 0x40 : 0x3c);
    Call f(s, r.initialize, port);
    auto& c = f.c;
    const Rules rules{c.r(3)};
    Word pool, message;
    if constexpr (r == france) {
        f.save<27>();
        c.set(31, rules.base);
        message = f.load(28, -0x7ba8);
        pool = f.load(27, season.source);
    } else {
        f.save<32>();
        f.spill(31);
        if constexpr (wide || r == italy || r == argentina || r == belgium || r == greece) {
            c.set(31, rules.base);
            f.spill(30);
            c.set(30, c.toc(r == italy ? -0x7ba8 : season.source));
            f.spill(29);
            c.set(29, c.toc(r == italy ? season.source : -0x7ba8));
            if constexpr (wide) f.spill(28);
            pool = c.r(r == italy ? 29 : 30);
            message = c.r(r == italy ? 30 : 29);
        } else {
            pool = f.load(31, season.source);
            f.spill(30);
            message = f.load(30, -0x7ba8);
            f.spill(29);
            c.set(29, rules.base);
        }
    }
    f.save_link();
    c.set(0, season.count);
    f.allocate_frame(frame);
    c.put8(rules.count(), season.count);
    const Word count = f.keep(0, c.i8(rules.count()));
    c.set(3, count * 12);
    f.service<0x10775130, try_modern_allocator, allocator_entries>(
        afterAllocation, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    c.put32(rules.windows(), c.r(3));
    const Word first = f.keep(season.pointers[0], c.u32(rules.windows()));
    if (f.present(first)) {
        firstOpening<r>(c, first);
        for (unsigned i = 1; i < 2 * season.count; ++i) {
            const Word row = f.keep(season.pointers[i], c.u32(rules.windows())) + 6 * i;
            const auto date = season.dates[i];
            c.put8(row, r.id);
            c.put8(row + 1, i / 2);
            c.put8(row + 2, date.weekday);
            c.put8(row + 3, date.day);
            c.put8(row + 4, date.month);
            c.put8(row + 5, !(i & 1));
        }
    } else {
        compat::source_alert(f, pool, message, {season.line, 0x40, 0x38, afterAllocation + 0x28},
                             {0, season.format, season.format + 13});
        const Word running = f.load(3, -0x7bac);
        c.put8(running, f.keep(0, 0));
    }
    if constexpr (r == france) f.finish<27>(frame, c.r(3));
    else if constexpr (wide) f.restore<28>(frame);
    else f.restore<29>(frame);
}
} // namespace cm::aot::national_transfer_rules

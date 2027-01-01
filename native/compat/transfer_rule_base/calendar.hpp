#pragma once
#include "windows.hpp"
#include "contract_manager_adapter.hpp"

namespace cm::aot::transfer_rule_base {
struct Countdown : Calendar {
    using Calendar::Calendar;
    Word today{};
    Word chosen() const { return c.sp() + 0x38; }
    Word deadline() const { return c.sp() + 0xc4; }

    bool closesThisYear(Window window) {
        const Word day = keep(4, c.u8(window.endDay()));
        c.set(27, today + 2);
        const Word weekday = keep(7, c.u8(window.endWeekday()));
        c.set(3, c.sp() + 0xb4);
        const Word month = keep(0, c.u8(window.endMonth()));
        c.set(4, std::int8_t(day));
        c.set(6, c.u16(today + 2));
        c.set({{7, Word(std::int8_t(weekday))}, {5, Word(std::int8_t(month))}});
        return compareDay(today, {0xb4, 0x9c, 0xbc, 0x105c5378}, false);
    }

    void setDeadline(bool thisYear) {
        // The window and its calendar fields can change in the date
        // calls. The original builds the date a second time.
        const Window window{keep(thisYear ? 5 : 7, c.u32(chosen()))};
        const Word result = keep(3, c.sp() + (thisYear ? 0xac : 0xa4));
        const Word year = keep(thisYear ? 6 : 5, c.u16(today + 2));
        const Word day = keep(4, c.u8(window.endDay()));
        const Word month = keep(thisYear ? 0 : 6, c.u8(window.endMonth()));
        if (!thisYear) c.set(0, year + 1);
        const Word weekday = keep(7, c.u8(window.endWeekday()));
        c.set({{4, Word(std::int8_t(day))}, {5, Word(std::int8_t(month))},
               {6, std::uint16_t(year + !thisYear)}, {7, Word(std::int8_t(weekday))}});
        owned<try_modern_date>(0x107156f0, thisYear ? 0x105c540c : 0x105c5458);
        const Word leap = keep(0, c.u8(result + 4));
        const Word endYear = keep(4, c.u16(result + 2));
        const Word endDay = keep(3, c.i16(result));
        c.put16(deadline() + 2, endYear);
        c.put16(deadline(), endDay);
        c.put8(deadline() + 4, leap);
    }

    Word days(Rules rules) {
        c.set(3, deadline());
        owned<try_modern_date>(0x10715880, 0x105c5050);
        if (!flag(find(rules, today, chosen(), true))) return 365;
        const Window window{keep(5, c.u32(chosen()))};
        if (!present(window.base)) return 365;
        setDeadline(closesThisYear(window));
        c.set(4, c.u32(today));
        c.set(3, deadline());
        c.set(5, c.u32(today + 4));
        owned<try_modern_date>(0x10718130, 0x105c5480);
        return std::uint16_t(c.r(3));
    }
};

inline void daysLeft(State& s, Port* port) {
    Countdown f(s, 0x105c5030, port);
    f.save<26>();
    f.today = f.load(31, -0x7b80);
    const Rules rules{f.keep(26, f.c.r(3))};
    f.push(0xf0);
    f.finish<26>(0xf0, f.days(rules));
}

// Return the next month and the contract's end month through four
// pointers. In December the start month wraps to January. For equal
// months the end year still comes from today's year plus one.
inline void contractMonths(State& s, Port* port) {
    Call f(s, 0x105c49b0, port);
    auto& c = f.c;
    f.save<26>();
    const Word today = f.load(31, -0x7b80);
    const Word person = f.keep(26, c.r(4));
    const Word startMonth = f.keep(27, c.r(6)), startYear = f.keep(28, c.r(7));
    const Word endMonth = f.keep(29, c.r(8)), endYear = f.keep(30, c.r(9));
    c.set(3, today);
    f.push(0x50);
    f.owned<try_modern_date>(0x10718360, 0x105c49e0);
    c.put8(startMonth, f.keep(0, c.r(3) + 1));
    const Word year = f.keep(0, c.u16(today + 2));
    c.set(31, today + 2);
    c.put16(startYear, year);
    const Word month = f.keep(0, c.i8(startMonth));
    c.compare(0, Int(month), 11);
    if (Int(month) > 11) {
        c.put8(startMonth, f.keep(0, 0));
        const Word initial = f.keep(3, c.u16(startYear));
        c.put16(startYear, f.keep(0, initial + 1));
    }
    const Word manager = f.load(3, -0x7b7c);
    c.set(4, person);
    c.set(3, c.u32(manager));
    f.owned<try_modern_contract_manager>(0x10089e40, 0x105c4a24);
    c.put8(endMonth, c.r(3));
    const Word start = f.keep(3, c.u8(startMonth));
    const Word end = f.keep(0, c.u8(endMonth));
    const auto first = std::int8_t(start), last = std::int8_t(end);
    c.set(3, first);
    c.set(0, last);
    c.compare(0, first, last);
    if (first < last) c.put16(endYear, f.keep(0, c.u16(startYear)));
    else {
        const Word current = f.keep(3, c.u16(today + 2));
        c.put16(endYear, f.keep(0, current + 1));
    }
    f.finish<26>(0x50, c.r(3));
}
} // namespace cm::aot::transfer_rule_base

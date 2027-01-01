#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "contract_manager_adapter.hpp"
#include "date_adapter.hpp"

namespace cm::aot::national_transfer_rules {
struct ContractRange : Call {
    using Call::Call;
    Word today{}, firstMonth{}, firstYear{}, lastMonth{}, lastYear{}, person{};

    void arguments() {
        firstMonth = c.r(6);
        firstYear = c.r(7);
        lastMonth = c.r(8);
        lastYear = c.r(9);
        person = c.r(10);
    }
    bool youngerThan(Int threshold) {
        const Int age = std::int8_t(c.u16(person + 92));
        c.set(0, age);
        c.compare(0, age, threshold);
        return age < threshold;
    }
    void normalize(Word month, Word year) {
        const Word value = keep(3, c.u8(month));
        const Int current = std::int8_t(value);
        c.set(0, current);
        c.compare(0, current, 11);
        if (current > 11) {
            c.put8(month, keep(0, value - 12));
            const Word y = keep(3, c.u16(year));
            c.put16(year, keep(0, y + 1));
        }
    }
    void start(Word back, Word offset, unsigned updated) {
        owned<try_modern_date>(0x10718360, back);
        c.put8(firstMonth, keep(0, c.r(3) + offset));
        const Word year = keep(0, c.u16(today + 2));
        if (updated) c.set(updated, today + 2);
        c.put16(firstYear, year);
        normalize(firstMonth, firstYear);
    }
    void threeMonths() {
        const Word month = keep(3, c.u8(firstMonth));
        c.put8(lastMonth, keep(0, month + 3));
        c.put16(lastYear, keep(0, c.u16(firstYear)));
        normalize(lastMonth, lastYear);
    }
    Int compareMonths() {
        const Word start = keep(3, c.u8(firstMonth));
        const Word end = keep(0, c.u8(lastMonth));
        const Int a = std::int8_t(start), b = std::int8_t(end);
        c.set({{3, a}, {0, b}});
        c.compare(0, a, b);
        return a - b;
    }
    void expiry() {
        if (compareMonths() < 0) c.put16(lastYear, keep(0, c.u16(firstYear)));
        else {
            // Use the current year, even if normalizing the start already
            // advanced its own year. The output pointers can also alias.
            const Word year = keep(3, c.u16(today + 2));
            c.put16(lastYear, keep(0, year + 1));
        }
    }
    bool reversed() {
        const Word start = keep(3, c.u16(firstYear));
        const Word end = keep(0, c.u16(lastYear));
        c.compare_logical(0, start, end);
        return start > end || (start == end && compareMonths() > 0);
    }
    void copyEnd() {
        c.put8(firstMonth, keep(0, c.u8(lastMonth)));
        c.put16(firstYear, keep(0, c.u16(lastYear)));
    }
    void english(Word entry) {
        save<23>();
        c.set({{24, c.r(4)}, {25, c.r(5)}, {26, firstMonth}, {27, firstYear}});
        today = load(29, -0x7b80);
        c.set({{23, c.r(3)}, {30, lastMonth}, {31, lastYear}, {28, person},
               {4, 19}, {5, 5}, {6, 1998}, {7, Word(-1)}});
        push(0x70);
        const Word cutoff = c.sp() + 0x38;
        c.set(3, cutoff);
        owned<try_modern_date>(0x107156f0, entry + 0x4c);
        // Only the day numbers are compared. A year comparison here
        // changes the route for young players early in the season.
        const Int now = c.i16(today);
        c.set(3, now);
        const Int day = c.i16(cutoff);
        c.set(0, day);
        c.compare(0, now, day);
        if (now > day && youngerThan(24)) {
            c.set({{3, c.r(23)}, {4, c.r(24)}, {5, c.r(25)}, {6, firstMonth}, {7, firstYear},
                   {8, lastMonth}, {9, lastYear}, {10, person}});
            owned<try_modern_transfer_rule_base>(0x105c49b0, entry + 0x90);
        } else {
            c.set(3, today);
            start(entry + 0x9c, 1, 0);
            threeMonths();
        }
        finish<23>(0x70, c.r(3));
    }
};

template<Region r> void contractMonths(State& s, Port* port) {
    constexpr bool separate = r == brazil || r == finland || r == poland || r == russia;
    constexpr bool scottish = r == scotland;
    constexpr Word lead = r == brazil || r == poland || r == russia || r == northernIreland ? 3 : 1;
    constexpr unsigned first = scottish ? 25 : 26;
    constexpr unsigned current = scottish ? 28 : separate ? 31 : 27;
    constexpr Word frame = scottish ? 0x60 : 0x50;
    const Word entry = s.pc;
    ContractRange f(s, entry, port);
    auto& c = f.c;
    f.arguments();
    if constexpr (r == england) return f.english(entry);
    f.save<first>();
    f.today = f.load(current, -0x7b80);
    const Word team = f.keep(first, c.r(4));
    if constexpr (scottish) {
        c.set({{26, f.firstMonth}, {29, f.firstYear}, {30, f.lastMonth}, {31, f.lastYear}, {27, f.person}});
    } else {
        constexpr unsigned base = separate ? 27 : 28;
        c.set({{base, f.firstMonth}, {base + 1, f.firstYear}, {base + 2, f.lastMonth}, {base + 3, f.lastYear}});
    }
    c.set(3, f.today);
    f.push(frame);
    f.start(entry + (scottish ? 0x34 : 0x30), lead, current);

    const Word manager = f.load(3, -0x7b7c);
    c.set(4, team);
    c.set(3, c.u32(manager));
    f.owned<try_modern_contract_manager>(0x10089e40, entry + (scottish ? 0x78 : 0x74));
    c.put8(f.lastMonth, c.r(3));
    if constexpr (scottish) {
        if (f.youngerThan(22)) f.expiry();
        else f.threeMonths();
    } else {
        f.expiry();
        if constexpr (r == northernIreland) {
            if (f.reversed()) f.copyEnd();
        } else if constexpr (!separate) f.copyEnd();
    }
    f.finish<first>(frame, c.r(3));
}
} // namespace cm::aot::national_transfer_rules

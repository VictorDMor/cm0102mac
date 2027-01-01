#pragma once
#include "compat/national_transfer_rules/regions.hpp"
#include "compat/transfer_rule_base/windows.hpp"

namespace cm::aot::national_transfer_rules {
struct Counters : Call {
    using Call::Call;
    Word manager{}, total{}, date{};
    Rules rules{};
    static constexpr Word clubBytes = 584, stride = 16, table = 0xa4c;

    bool fixedDay(Word entry) {
        spill(31);
        manager = load(31, -0x7b40);
        c.set(5, 5);
        spill(30);
        c.set(6, 1998);
        total = load(30, -0x7b50);
        c.set(7, Word(-1));
        spill(29);
        c.set({{29, date}, {4, 20}});
        spill(28);
        c.set(28, rules.base);
        push(0x50);
        c.set(3, c.sp() + 0x38);
        owned<try_modern_date>(0x107156f0, entry + 0x44);
        const Int current = c.i16(date);
        c.set(4, current);
        const Int target = c.i16(c.r(3));
        c.set(0, target);
        c.compare(0, current, target);
        return current == target;
    }

    bool beforeSecondWindow(Word entry) {
        spill(31);
        manager = load(31, -0x7b40);
        spill(30);
        total = load(30, -0x7b50);
        spill(29);
        c.set(29, rules.base);
        spill(28);
        c.set(28, date);
        push(0x60);
        const Word dates = keep(5, c.u32(rules.windows()));
        const transfer_rule_base::Window next{dates + transfer_rule_base::Window::size};
        const Word opening = c.sp() + 0x40, prior = c.sp() + 0x48, copy = c.sp() + 0x38;
        c.set(3, opening);
        c.set(6, c.u16(date + 2));
        const Word day = keep(4, c.u8(next.startDay()));
        const Word weekday = keep(7, c.u8(next.startWeekday()));
        const Word month = keep(0, c.u8(next.startMonth()));
        c.set({{4, std::int8_t(day)}, {7, std::int8_t(weekday)}, {5, std::int8_t(month)}});
        owned<try_modern_date>(0x107156f0, entry + 0x54);
        c.set({{3, prior}, {4, opening}, {5, 1}});
        owned<try_modern_date>(0x10717b20, entry + 0x64);

        const Word first = keep(0, c.u32(prior));
        c.set(4, 0);
        const Word last = keep(5, c.u32(prior + 4));
        c.put32(copy, first);
        const Word year = keep(0, c.u16(date + 2));
        const Word previousYear = keep(3, c.u16(copy + 2));
        c.put32(copy + 4, last);
        c.compare_logical(0, previousYear, year);
        bool reset = false;
        if (year == previousYear) {
            const Int previous = c.i16(copy);
            c.set(3, previous);
            const Int current = c.i16(date);
            c.set(0, current);
            c.compare(0, previous, current);
            reset = previous == current;
        }
        c.set(4, reset);
        c.compare(0, reset, 0);
        return reset;
    }

    void clear(bool both) {
        const unsigned scratch = both ? 4 : 3;
        const Word cell = load(scratch, -0x7be8);
        c.set({{5, 0}, {both ? 3u : 4u, 0}});
        Word club = keep(6, c.u32(cell));
        for (Word i = 0; ; ++i) {
            const Word count = keep(0, c.u32(total));
            c.compare(0, Int(i), Int(count));
            if (Int(i) >= Int(count)) return;
            const Word nation = keep(scratch, c.u32(club + 44));
            const Word local = keep(0, c.u32(rules.nation()));
            c.compare_logical(0, nation, local);
            if (nation == local) {
                const Word transfers = keep(scratch, c.u32(manager));
                const Word id = keep(0, c.u32(club));
                const Word records = keep(scratch, c.u32(transfers + table));
                const Word location = records + keep(0, stride * id);
                if (both) c.set(4, location);
                c.put8(location, 0);
                if (both) c.put8(location + 1, 0);
            }
            c.set(5, i + 1);
            club = keep(6, club + clubBytes);
        }
    }

    void increment(Word field) {
        const Word value = keep(3, c.u8(field));
        c.put8(field, keep(0, value + 1));
    }
    void firstCounter(Word club) {
        const Word cell = load(3, -0x7b40);
        const Word id = keep(0, c.u32(club));
        const Word transfers = keep(3, c.u32(cell));
        const Word offset = keep(4, stride * id);
        const Word records = keep(5, c.u32(transfers + table));
        increment(records + offset);
    }
    void frenchCounter(Word club, Word offer) {
        const Word cell = load(3, -0x7b40);
        const Word category = keep(0, c.u8(offer + 55));
        const Word transfers = keep(4, c.u32(cell));
        const Word id = keep(3, c.u32(club));
        const bool second = flag(category);
        const Word records = keep(4, c.u32(transfers + table));
        const Word address = keep(4, records + keep(0, stride * id));
        increment(address + second);
    }
};

template<Region r> void resetCounters(State& s, Port* port) {
    constexpr bool fixed = r == england || r == ireland;
    const Word entry = s.pc;
    Counters f(s, entry, port);
    f.save<32>();
    f.rules = Rules{f.c.r(3)};
    f.date = f.c.r(4);
    if (fixed ? f.fixedDay(entry) : f.beforeSecondWindow(entry)) f.clear(r == france);
    f.restore<28>(fixed ? 0x50 : 0x60);
}

template<Region r> void countTransfer(State& s, Port* port) {
    Counters f(s, s.pc, port);
    auto& c = f.c;
    const Rules rules{c.r(3)};
    const Word offer = c.r(4);
    const Word index = f.keep(0, c.u32(offer + 8));
    if constexpr (r == france || r == argentina) {
        constexpr unsigned clubReg = r == france ? 5 : 4;
        const Word cell = f.load(clubReg + 1, -0x7be8);
        const Word offset = f.keep(clubReg, index * Counters::clubBytes);
        const Word country = f.keep(0, c.u32(rules.nation()));
        const Word clubs = f.keep(3, c.u32(cell));
        const Word club = f.keep(clubReg, clubs + offset);
        const Word nation = f.keep(3, c.u32(club + 44));
        c.compare_logical(0, nation, country);
        if (nation == country) {
            if constexpr (r == france) f.frenchCounter(club, offer);
            else f.firstCounter(club);
        }
    } else {
        const Word cell = f.load(3, -0x7be8);
        const Word offset = f.keep(0, index * Counters::clubBytes);
        const Word clubs = f.keep(3, c.u32(cell));
        const Word club = f.keep(5, clubs + offset);
        const Word country = f.keep(4, c.u32(club + 44));
        if (f.present(country)) {
            const Word key = f.load(3, r == england ? -0x7a10 : -0x7574);
            const Word nation = f.keep(4, c.u32(country + 104));
            const Word id = f.keep(0, c.u32(key));
            c.compare(0, Int(nation), Int(id));
            if (nation == id) f.firstCounter(club);
        }
    }
    c.finish();
}
} // namespace cm::aot::national_transfer_rules

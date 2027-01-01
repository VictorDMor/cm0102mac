#pragma once
#include "rules.hpp"
#include "date_adapter.hpp"

namespace cm::aot::transfer_rule_base {
struct Window {
    Word base;
    static constexpr Word size = 12;
    Word startMonth() const { return base + 4; }
    Word endMonth() const { return base + 10; }
    Word startDay() const { return base + 3; }
    Word endDay() const { return base + 9; }
    Word startWeekday() const { return base + 2; }
    Word endWeekday() const { return base + 8; }
};

// All three original queries inline the same inclusive test. They use
// different stack slots for date temporaries, which a date call can see.
struct WindowTest {
    Word converted, copy, adjacent, back;
};
struct WindowSites {
    WindowTest lateStart, earlyEnd, start, end;
};
inline constexpr WindowSites single{
    {0x88, 0x50, 0x90, 0x105c4ac0}, {0x78, 0x48, 0x80, 0x105c4b58},
    {0x68, 0x40, 0x70, 0x105c4be8}, {0x58, 0x38, 0x60, 0x105c4c78}};
inline constexpr WindowSites search{
    {0x60, 0x50, 0x58, 0x105c4d74}, {0x70, 0x48, 0x68, 0x105c4e0c},
    {0x80, 0x40, 0x78, 0x105c4e9c}, {0x90, 0x38, 0x88, 0x105c4f2c}};
inline constexpr WindowSites remaining{
    {0x64, 0x54, 0x5c, 0x105c509c}, {0x74, 0x4c, 0x6c, 0x105c5134},
    {0x84, 0x44, 0x7c, 0x105c51c8}, {0x94, 0x3c, 0x8c, 0x105c5258}};

struct Calendar : Call {
    using Call::Call;
    enum class Query { single, search, remaining };

    // The test for an opening is boundary < tomorrow, for a closing
    // boundary > yesterday. The signed day comparison also leaves the
    // XOR shift and its carry for subsequent guest calls.
    bool compareDates(Word boundary, Word other, bool opening) {
        const Word year = keep(3, c.u16(boundary + 2));
        const Word limit = keep(0, c.u16(other + 2));
        c.compare_logical(0, year, limit);
        if (year != limit) return flag(opening ? year < limit : year > limit);
        const Word date = keep(opening ? 0 : 4, c.i16(boundary));
        const Word neighbor = keep(opening ? 4 : 0, c.i16(other));
        const Word difference = date ^ neighbor;
        carry(difference, 1);
        c.set(3, Word(Int(difference) >> 1));
        return flag(opening ? Int(date) < Int(neighbor) : Int(date) > Int(neighbor));
    }

    bool compareDay(Word day, WindowTest site, bool opening) {
        owned<try_modern_date>(0x107156f0, site.back);
        const Word date = keep(3, c.u32(c.sp() + site.converted));
        c.set(4, day);
        const Word tail = keep(0, c.u32(c.sp() + site.converted + 4));
        c.set(5, 1);
        c.put32(c.sp() + site.copy, date);
        c.set(3, c.sp() + site.adjacent);
        c.put32(c.sp() + site.copy + 4, tail);
        owned<try_modern_date>(opening ? 0x10717890 : 0x10717b20, site.back + 0x20);
        return compareDates(c.sp() + site.copy, c.sp() + site.adjacent, opening);
    }

    bool contains(Window window, Word day, Query query) {
        const auto& sites = query == Query::single ? single : query == Query::search ? search : remaining;
        if (query == Query::single) c.set(0, c.u8(window.endMonth()));
        const Word start = keep(3, c.u8(window.startMonth()));
        if (query != Query::single) c.set(0, c.u8(window.endMonth()));
        const Word first = keep(5, std::int8_t(start));
        const Word last = keep(0, std::int8_t(c.r(0)));
        c.compare(0, Int(first), Int(last));
        // The original decides whether the year wraps from the months
        // alone. Equal months always use the within-year test.
        const bool wraps = Int(first) > Int(last);
        const auto opening = wraps ? sites.lateStart : sites.start;
        const Word date = keep(4, c.u8(window.startDay()));
        if (query == Query::remaining) c.set(27, day + 2);
        else c.set(3, c.sp() + opening.converted);
        const Word weekday = keep(7, c.u8(window.startWeekday()));
        c.set(3, c.sp() + opening.converted);
        c.set(6, c.u16(day + 2));
        c.set({{4, Word(std::int8_t(date))}, {7, Word(std::int8_t(weekday))}});
        const bool afterStart = compareDay(day, opening, true);
        // A wrapping period accepts either side of New Year. An
        // ordinary period requires both bounds to hold.
        if (wraps && afterStart) return true;
        if (!wraps && !afterStart) return false;

        // Re-read the closing specification after building the first date.
        const auto closing = wraps ? sites.earlyEnd : sites.end;
        const Word end = keep(4, c.u8(window.endDay()));
        c.set(3, c.sp() + closing.converted);
        const Word month = keep(0, c.u8(window.endMonth()));
        const Word lastWeekday = keep(7, c.u8(window.endWeekday()));
        c.set(4, std::int8_t(end));
        c.set(6, c.u16(day + 2));
        c.set({{5, Word(std::int8_t(month))}, {7, Word(std::int8_t(lastWeekday))}});
        return compareDay(day, closing, false);
    }

    // In the remaining-days query the output pointer is the address of
    // a local. Computing it also sets XER carry and records the result.
    bool outputAddress(Word output, bool local) {
        if (!local) return present(output);
        c.s.wr<1>(guest::reg::xer_ca, output < c.sp());
        record(keep(0, output));
        return output != 0;
    }

    bool find(Rules rules, Word day, Word output, bool local) {
        Word count;
        for (Word index = 0;; ++index) {
            const Word offset = index * Window::size;
            c.set(local ? 30 : 29, index);
            c.set(local ? 28 : 30, offset);
            const Word raw = keep(4, c.u8(rules.count()));
            const Word slot = keep(3, std::int8_t(index));
            count = keep(0, std::int8_t(raw));
            c.compare(0, Int(slot), Int(count));
            if (Int(slot) >= Int(count)) break;
            const Word start = keep(0, c.u32(rules.windows()));
            const Window window{keep(local ? 29 : 31, start + offset)};
            if (!flag(contains(window, day, local ? Query::remaining : Query::search))) continue;
            if (outputAddress(output, local)) {
                c.set(0, slot);
                const Word list = keep(3, c.u32(rules.windows()));
                c.put32(output, keep(0, list + slot * Window::size));
            }
            return true;
        }
        // Exactly zero means unrestricted. A negative signed count
        // also skips the list, but does not take the unrestricted path.
        if (flag(count)) return false;
        if (outputAddress(output, local)) c.put32(output, keep(0, 0));
        return true;
    }
};

inline void inWindow(State& s, Port* port) {
    Calendar f(s, 0x105c4a70, port);
    f.save<32>();
    f.spill(31);
    const Window window{f.keep(31, f.c.r(5))};
    f.spill(30);
    const Word day = f.keep(30, f.c.r(4));
    f.push(0xa0);
    f.restore<30>(0xa0, f.contains(window, day, Calendar::Query::single));
}

inline void findWindow(State& s, Port* port) {
    Calendar f(s, 0x105c4d10, port);
    f.save<26>();
    const Rules rules{f.keep(26, f.c.r(3))};
    const Word day = f.keep(27, f.c.r(4));
    const Word output = f.keep(28, f.c.r(5));
    f.c.set({{29, 0}, {30, 0}});
    f.push(0xb0);
    f.finish<26>(0xb0, f.find(rules, day, output, false));
}
} // namespace cm::aot::transfer_rule_base

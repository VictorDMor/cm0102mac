#pragma once
#include "event.hpp"

namespace cm::aot::staff_records {
// Fields in one 220-byte manager record. Each spell holds a club key,
// a starting date and an ending date. Date assignments copy five bytes
// in year, day, leap order and preserve the three bytes of padding.
// Lookup and job changes share the date operations. Lookup updates the
// longest spell first. Changes handle the shortest first and may use
// the end date already held in the current spell.
template<bool Moving> struct Spells : Event {
    using Event::Event;
    static constexpr Word current = 80, longest = 100, shortest = 120, staff = 140;
    static constexpr unsigned year = Moving ? 29 : 30, todayYear = Moving ? 6 : 5, duration = Moving ? 24 : 27;
    Word row() const { return c.r(Moving ? 31 : 29); }
    Word person() const { return c.r(Moving ? 26 : 28); }
    Word today() const { return c.r(Moving ? 30 : 31); }

    bool beforeStart() {
        c.set(4, c.toc(-0x7a9c));
        c.set(year, today() + 2);
        c.set(todayYear, c.u16(today() + 2));
        c.set(3, c.u32(c.r(4)));
        c.set(0, c.u32(c.r(4) + 4));
        c.put32(c.sp() + 0x40, c.r(3));
        c.set(3, c.u16(c.sp() + 0x42));
        c.put32(c.sp() + 0x44, c.r(0));
        c.compare_logical(0, c.r(3), c.r(todayYear));
        if (c.r(3) == c.r(todayYear)) {
            c.set(4, Word(c.i16(c.sp() + 0x40)));
            c.set(0, Word(c.i16(today())));
            const auto different = c.r(4) ^ c.r(0);
            carry(different, 1);
            c.set(3, Word(Int(different) >> 1));
            c.set(0, (c.r(3) - (different & c.r(4))) >> 31);
        } else c.set(0, c.r(3) > c.r(todayYear));
        record(c.r(0));
        return c.r(0);
    }

    void date(Word dest, Word source, Word year) {
        c.set(0, c.u16(year));
        c.put16(dest + 2, c.r(0));
        c.set(0, Word(c.i16(source)));
        c.put16(dest, c.r(0));
        c.set(0, c.u8(source + 4));
        c.put8(dest + 4, c.r(0));
    }
    void date(Word dest, Word source) { date(dest, source, source + 2); }

    void snapshot(Word spell, bool storedEnd = false) {
        c.set(0, c.u32(row() + current));
        c.put32(row() + spell, c.r(0));
        date(row() + spell + 4, row() + current + 4);
        if (storedEnd) date(row() + spell + 12, row() + current + 12);
        else date(row() + spell + 12, today(), c.r(year));
    }

    bool sameStart() {
        c.set(0, c.u32(row() + current + 4));
        c.set(4, 0);
        c.set(5, c.u32(row() + current + 8));
        c.put32(c.sp() + 0x38, c.r(0));
        c.set(0, c.u16(row() + shortest + 6));
        c.set(3, c.u16(c.sp() + 0x3a));
        c.put32(c.sp() + 0x3c, c.r(5));
        c.compare_logical(0, c.r(3), c.r(0));
        if (c.r(3) == c.r(0)) {
            c.set(3, Word(c.i16(c.sp() + 0x38)));
            c.set(0, Word(c.i16(row() + shortest + 4)));
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (c.r(3) == c.r(0)) c.set(4, 1);
        }
        c.compare(0, Int(c.r(4)), 0);
        return c.r(4);
    }

    void compareDuration(Word spell, Word back) {
        c.set({{4, c.u32(row() + spell + 4)}, {3, row() + spell + 12}});
        c.set(5, c.u32(row() + spell + 8));
        owned<try_modern_date>(0x10718130, back);
        c.set({{4, c.u32(row() + current + 4)}, {duration, c.r(3)}});
        c.set(5, c.u32(row() + current + 8));
        c.set(3, today());
        owned<try_modern_date>(0x10718130, back + 20);
        c.compare(0, Int(c.r(3)), Int(c.r(duration)));
        if (spell == longest ? Int(c.r(3)) > Int(c.r(duration)) : Int(c.r(3)) < Int(c.r(duration)))
            snapshot(spell, Moving && spell == longest);
    }
};
} // namespace cm::aot::staff_records

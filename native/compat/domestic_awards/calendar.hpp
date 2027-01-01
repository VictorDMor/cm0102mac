#pragma once
#include "compat/domestic_awards/group.hpp"
#include "date_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "month_award_adapter.hpp"
#include <initializer_list>

namespace cm::aot::domestic_awards {
struct Occasion {
    Word day, month; // The calendar constructor takes a zero-based month.
    Int weekday = -1;
};

struct Daily : Call {
    guest::Cpu& c = cpu;
    Group group;
    Word today;
    Daily(State& s, Word entry, Port* port) : Call(s, entry, port), group{c.r(3)}, today(c.r(4)) {}

    // Three forms of saved register frame occur in these callbacks.
    // Keep the table cells, not the values, for subsequent selections.
    template<unsigned First, unsigned Receiver = First>
    void start(Word bytes, Occasion day, unsigned firstCell, std::initializer_list<Int> cells) {
        save<First>();
        c.set(Receiver + 1, today);
        unsigned reg = firstCell;
        for (Int cell : cells) {
            c.set(reg, c.toc(cell));
            switch (reg - firstCell) {
            case 1: c.set(Receiver, group.address); break;
            case 2: c.set(4, day.day); break;
            case 3: c.set(5, day.month); break;
            case 4: c.set(7, Word(day.weekday)); break;
            }
            ++reg;
        }
        if (cells.size() < 3) c.set(4, day.day);
        if (cells.size() < 4) c.set(5, day.month);
        if (cells.size() < 5) c.set(7, Word(day.weekday));
        push(bytes);
    }

    // The group and date occupy r28 and r29. A third cell is kept
    // below them. Croatia uses the edition's second division in r31.
    void threeCells(Occasion day, Int low, Int high, Int third) {
        save<27>();
        c.set(29, today);
        c.set(30, c.toc(low));
        c.set(31, c.toc(high == -0x6a44 && nationalCroatianSecond(c)
                            ? croatia_second::national_division_slot : high));
        c.set(28, group.address);
        c.set(27, c.toc(third));
        c.set({{4, day.day}, {5, day.month}, {7, Word(day.weekday)}});
        push(0x70);
    }

    void pair(Word bytes, Occasion day, Int top, Int second) {
        save<32>();
        spill(31);
        c.set(31, c.toc(top));
        c.set(5, day.month);
        spill(30);
        c.set(7, Word(day.weekday));
        c.set(30, c.toc(second));
        spill(29);
        c.set(29, today);
        c.set(4, day.day);
        spill(28);
        c.set(28, group.address);
        push(bytes);
    }

    void single(Word bytes, Occasion day, Int slot) {
        save<32>();
        spill(31);
        c.set(31, c.toc(slot));
        c.set(5, day.month);
        spill(30);
        c.set(30, today);
        c.set(7, Word(day.weekday));
        spill(29);
        c.set(29, group.address);
        push(bytes);
    }

    // Two-register frame, optionally keeping a league cell in r29.
    void competition(Word bytes, Occasion day, Int cell = 0) {
        save<32>();
        spill(31);
        c.set(31, today);
        c.set(5, day.month);
        spill(30);
        c.set(30, group.address);
        c.set(7, Word(day.weekday));
        if (cell) {
            spill(29);
            c.set(29, c.toc(cell));
        }
        push(bytes);
    }

    // A calendar match compares the year first, then the signed day
    // number. The other four bytes are copied even on a year mismatch.
    bool due(Word offset, Word back, Occasion later = {}) {
        c.set(6, c.u16(today + 2));
        return onDate(offset, offset - (offset == 0x60 || offset == 0x58 ? 16 : 8), back, later);
    }

    // Some groups have already tested the year in r6. The constructor
    // destination and the eight-byte comparison copy are separate slots.
    bool onDate(Word offset, Word copyOffset, Word back, Occasion later) {
        c.set(3, c.sp() + offset);
        if (later.day) {
            c.set(4, later.day);
            c.set(5, later.month);
            c.set(7, Word(later.weekday));
        }
        owned<try_modern_date>(0x107156f0, back);
        const auto copy = c.sp() + copyOffset;
        c.set(0, c.u32(c.r(3)));
        c.set(4, 0);
        c.set(5, c.u32(c.r(3) + 4));
        c.put32(copy, c.r(0));
        c.set(0, c.u16(today + 2));
        c.set(3, c.u16(copy + 2));
        c.put32(copy + 4, c.r(5));
        c.compare_logical(0, c.r(3), c.r(0));
        if (c.r(3) == c.r(0)) {
            c.set(3, Word(c.i16(copy)));
            c.set(0, Word(c.i16(today)));
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (c.r(3) == c.r(0)) c.set(4, 1);
        }
        c.compare(0, Int(c.r(4)), 0);
        return c.r(4);
    }

    bool expanded() {
        c.set(3, c.u32(group.nation()));
        c.set(0, c.u8(c.r(3) + 0x120) & 4);
        record(c.r(0));
        return c.r(0);
    }

    bool rollover(unsigned dayReg, Word back) {
        c.set(dayReg, Word(c.i16(today)));
        c.set(3, c.u32(group.nation()));
        owned<try_modern_key_nation>(0x10191f80, back);
        c.set(3, Word(std::int8_t(c.r(3))));
        c.set(0, c.toc(-0x7b44));
        c.set(3, c.r(0) + c.r(3) * 0x4c);
        c.set(0, c.u16(c.r(3) + 22));
        c.compare(0, Int(c.r(dayReg)), Int(c.r(0)));
        return c.r(dayReg) == c.r(0);
    }

    void advance(Word slot, Word back, bool nextYear = false) {
        c.set(3, c.u32(group.awards()));
        c.set(4, c.u16(today + 2));
        c.set(3, c.u32(Group::slot(c.r(3), slot)));
        if (nextYear) {
            c.set(0, c.r(4) + 1);
            c.set(4, c.r(0) & 0xffff);
        }
        owned<try_modern_month_award>(0x10442f70, back);
    }

    void update(Word back) {
        c.set(3, group.address);
        c.set(4, today);
        owned<try_modern_nation_awards>(0x10444490, back);
    }
};
} // namespace cm::aot::domestic_awards

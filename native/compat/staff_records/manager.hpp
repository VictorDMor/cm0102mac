#pragma once
#include "spells.hpp"

namespace cm::aot::staff_records {
struct Manager : Spells<false> {
    using Spells::Spells;
    bool locate() {
        c.set(3, c.toc(-0x7be4));
        c.set(5, c.u32(person()));
        c.set(3, c.u32(c.r(3)));
        c.set(4, c.r(3) - Records::slots);
        c.compare(0, Int(c.r(5)), Int(c.r(4)));
        if (Int(c.r(5)) >= Int(c.r(4))) {
            c.compare(0, Int(c.r(5)), Int(c.r(3)));
            if (Int(c.r(5)) < Int(c.r(3))) {
                c.set(3, c.u8(person() + 107));
                c.set(0, Word(std::int8_t(c.r(3))));
                record(c.r(0));
                if (!c.r(0)) return false;
                c.compare(0, Int(c.r(0)), 5);
                if (c.r(0) == 5) return false;
                c.set(3, c.toc(-0x79f4));
                c.set(0, c.r(5) - c.r(4));
                c.set(4, c.u32(c.r(27) + Records::totals));
                c.set(3, c.u32(c.r(3)));
                c.set(0, (c.r(3) + c.r(0)) * Records::stride);
                c.set(29, c.r(4) + c.r(0));
                return true;
            }
        }
        c.set(3, c.u32(person() + 28));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.u32(c.r(27) + Records::totals));
        c.set(0, c.r(0) * Records::stride);
        c.set(29, c.r(3) + c.r(0));
        return true;
    }

    // A recycled non-player profile may now be attached to a different
    // staff key. Clear the old totals first, then repeat the lookup.
    bool claim() {
        c.set(0, c.u32(row() + staff));
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) == Word(-1)) {
            c.set(0, Word(std::int8_t(c.r(30))));
            record(c.r(0));
            if (!c.r(0)) {
                c.set(3, 0);
                return false;
            }
            c.put32(row() + staff, c.r(5));
            return true;
        }
        c.compare(0, Int(c.r(0)), Int(c.r(5)));
        if (c.r(0) == c.r(5)) return true;
        c.set({{4, c.u32(person() + 28)}, {3, c.r(27)}});
        owned<try_modern_staff_records>(0x10388d90, 0x10388514);
        c.set({{3, c.r(27)}, {4, person()}, {5, c.r(30)}});
        owned<try_modern_staff_records>(0x103883d0, 0x10388524);
        return false;
    }

    void country(Word job, Word field, Word points) {
        c.set(3, c.u32(person() + job));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(3, c.u32(c.r(3) + 44));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(3, c.u32(c.r(3) + 104));
        c.set(0, c.u32(row() + field));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (c.r(3) == c.r(0)) return;
        c.put32(row() + field, c.r(3));
        c.set(0, 0);
        c.put32(row() + points, 0);
    }

    void start() {
        c.set(0, c.u32(row() + current));
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) != Word(-1)) return;
        c.set(3, c.u32(person() + 36));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(0, c.u32(c.r(3)));
        c.set({{3, c.sp() + 0x48}, {4, 13}, {5, 11}});
        c.put32(row() + current, c.r(0));
        c.set({{6, 1975}, {7, Word(-1)}});
        date(row() + current + 4, person() + 76);
        owned<try_modern_date>(0x107156f0, 0x1038864c);
        date(row() + current + 12, c.sp() + 0x48);
    }

    void updateSpells() {
        c.set(0, c.u32(row() + longest));
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) == Word(-1)) snapshot(longest);
        else {
            c.set(0, c.u32(row() + current));
            c.compare(0, Int(c.r(0)), -1);
            if (c.r(0) != Word(-1)) compareDuration(longest, 0x103886c8);
        }
        c.set(3, c.u32(row() + shortest));
        c.compare(0, Int(c.r(3)), -1);
        if (c.r(3) == Word(-1)) return snapshot(shortest);
        c.set(0, c.u32(row() + current));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (c.r(3) == c.r(0) && sameStart()) {
            date(row() + shortest + 12, today(), c.r(30));
            return;
        }
        c.set(0, c.u32(row() + current));
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) != Word(-1)) compareDuration(shortest, 0x103887e8);
    }

    void run() {
        save<26>();
        c.set(28, c.r(4));
        record(person());
        c.set({{31, c.toc(-0x7b80)}, {26, c.toc(-0x7ba8)}, {27, records.address},
               {29, c.toc(-0x4d94)}, {30, c.r(5)}});
        push(0x90);
        if (!person()) {
            alert(29, 26, {0xf6e, 0x58, 0x50, 0x10388414});
            stop(4, true);
            return finish<26>(0x90, 0);
        }
        if (!locate()) return finish<26>(0x90, 0);
        if (!claim()) return finish<26>(0x90, c.r(3));
        country(36, 204, 196);
        country(32, 208, 200);
        if (!beforeStart()) {
            start();
            updateSpells();
        }
        finish<26>(0x90, row());
    }
};
inline void manager(State& s, Port* p) { Manager(s, 0x103883d0, p).run(); }
} // namespace cm::aot::staff_records

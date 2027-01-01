#pragma once
#include "records.hpp"
#include "date_adapter.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::staff_records {
// A season ranks clubs by their managers' scores. Missing records sort
// to the end. Use the wrapped subtraction, including equal scores.
inline void compareManagers(State& s, Port* port) {
    Call f(s, 0x10389580, port);
    auto& c = f.cpu;
    f.save<32>();
    f.spill(31);
    c.set(31, c.toc(-0x7b48));
    f.spill(30);
    c.set(30, 0);
    f.spill(29);
    c.set(29, 0);
    f.spill(28);
    f.push(0x50);
    c.set(3, c.u32(c.r(3)));
    c.set(28, c.u32(c.r(4)));
    c.set(0, c.u32(c.r(3) + 144));
    c.compare_logical(0, c.r(0), 0);
    if (c.r(0)) {
        c.set({{3, c.u32(c.r(31))}, {4, c.r(0)}, {5, 1}});
        f.owned<try_modern_staff_records>(0x103883d0, 0x103895cc);
        c.set(30, c.r(3));
    }
    c.set(4, c.u32(c.r(28) + 144));
    c.compare_logical(0, c.r(4), 0);
    if (c.r(4)) {
        c.set({{3, c.u32(c.r(31))}, {5, 1}});
        f.owned<try_modern_staff_records>(0x103883d0, 0x103895e8);
        c.set(29, c.r(3));
    }
    auto absent = [&](unsigned reg) {
        c.compare_logical(0, c.r(reg), 0);
        return c.r(reg) == 0;
    };
    if (absent(30) && absent(29)) return f.restore<28>(0x50, 0);
    if (!absent(30) && absent(29)) return f.restore<28>(0x50, Word(-1));
    if (absent(30) && !absent(29)) return f.restore<28>(0x50, 1);
    c.set(3, c.u32(c.r(30) + 196));
    c.set(0, c.u32(c.r(29) + 196));
    f.restore<28>(0x50, c.r(0) - c.r(3));
}

struct Selection : Method {
    using Method::Method;

    // For the monthly vote compare the appointment to the cutoff.
    // The annual vote asks the reverse question, excluding equality.
    bool later(bool monthly) {
        c.compare_logical(0, c.r(5), c.r(3));
        if (c.r(5) != c.r(3)) c.set(0, monthly ? c.r(5) < c.r(3) : c.r(5) > c.r(3));
        else {
            if (monthly) {
                c.set(0, Word(c.i16(c.sp() + 0x38)));
                c.set(5, Word(c.i16(c.r(4) + 76)));
            } else {
                c.set(5, Word(c.i16(c.sp() + 0x38)));
                c.set(0, Word(c.i16(c.r(4) + 76)));
            }
            const auto diff = c.r(5) ^ c.r(0);
            c.set(3, Word(Int(diff) >> 1));
            carry(diff, 1);
            c.set(0, (c.r(3) - (diff & c.r(5))) >> 31);
        }
        record(c.r(0));
        return c.r(0);
    }

    void monthlyCandidate() {
        c.set(3, c.u32(c.r(29) + 176));
        c.set(27, c.u32(c.r(3) + c.r(30)));
        c.set(3, c.u32(c.r(27) + 144));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(0, c.u32(c.r(3) + 36));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        c.set({{4, c.r(31)}, {3, c.sp() + 0x40}, {5, 2}});
        owned<try_modern_date>(0x10717cb0, 0x10388ac0);
        c.set(0, c.u32(c.sp() + 0x40));
        c.set(4, c.u32(c.r(27) + 144));
        c.put32(c.sp() + 0x38, c.r(0));
        c.set(0, c.u32(c.sp() + 0x44));
        c.set(5, c.u16(c.sp() + 0x3a));
        c.set(3, c.u16(c.r(4) + 78));
        c.put32(c.sp() + 0x3c, c.r(0));
        if (later(true)) return;
        c.set({{3, c.r(24)}, {5, 1}});
        owned<try_modern_staff_records>(0x103883d0, 0x10388b2c);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(0, c.u32(c.r(3) + 216));
        c.compare(0, Int(c.r(0)), Int(c.r(26)));
        if (Int(c.r(0)) <= Int(c.r(26))) return;
        c.set(26, c.r(0));
        c.set(25, c.u32(c.r(27) + 144));
    }

    void month() {
        save<24>();
        c.set({{5, c.toc(-0x7b5c)}, {24, records.address}, {31, c.toc(-0x7b80)}, {26, 0},
               {28, c.toc(-0x7ba8)}, {25, 0}, {27, c.toc(-0x4d94)}});
        save_link();
        c.set(0, c.r(4) * 4);
        allocate_frame(0x90);
        c.set(3, c.u32(c.r(5)));
        c.set(29, c.u32(c.r(3) + c.r(0)));
        c.set(0, c.u8(c.r(29) + 67));
        c.compare(0, Int(c.r(0)), 2);
        if (c.r(0) != 2) {
            alert(27, 28, {0x104e, 0x50, 0x48, 0x10388a3c});
            stop(4, true);
            return finish<24>(0x90, 0);
        }
        c.set({{28, 0}, {30, 0}});
        for (;;) {
            c.set(0, Word(c.i16(c.r(29) + 62)));
            c.compare(0, Int(c.r(28)), Int(c.r(0)));
            if (Int(c.r(28)) >= Int(c.r(0))) break;
            monthlyCandidate();
            c.set(30, c.r(30) + 68);
            c.set(28, c.r(28) + 1);
        }
        finish<24>(0x90, c.r(25));
    }

    void annualCandidate() {
        c.set(3, c.u32(c.r(27)));
        c.set(4, c.u32(c.r(3) + 144));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return;
        c.set(3, c.u32(c.sp() + 0x48));
        c.set(0, c.u32(c.sp() + 0x4c));
        c.put32(c.sp() + 0x38, c.r(3));
        c.set(3, c.u16(c.r(4) + 78));
        c.set(5, c.u16(c.sp() + 0x3a));
        c.put32(c.sp() + 0x3c, c.r(0));
        if (!later(false)) return;
        c.set({{3, c.r(29)}, {5, 1}});
        owned<try_modern_staff_records>(0x103883d0, 0x10388c68);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(0, Word(c.i16(c.r(3) + 148)));
        c.compare(0, Int(c.r(0)), 0);
        if (!c.r(0)) return;
        c.set(0, c.u32(c.r(27)));
        c.set(30, c.r(30) + 1);
        c.put32(c.r(28), c.r(0));
        c.set(28, c.r(28) + 4);
    }

    void year() {
        save<26>();
        c.set({{27, c.r(4)}, {26, c.r(5)}});
        c.set({{4, c.toc(-0x7b80)}, {29, records.address}, {30, 0}, {5, 28}});
        push(0x70);
        c.set(3, c.sp() + 0x40);
        owned<try_modern_date>(0x10717cb0, 0x10388bb0);
        c.set(6, Word(c.i16(c.sp() + 0x40)));
        c.set(3, c.r(27));
        c.set(7, c.u16(c.sp() + 0x42));
        const auto count = Word(std::int16_t(c.r(26)));
        c.set(4, count);
        c.set(0, c.u8(c.sp() + 0x44));
        c.set(5, 4);
        c.put16(c.sp() + 0x48, c.r(6));
        c.set(6, c.toc(-0x4da0));
        c.put16(c.sp() + 0x4a, c.r(7));
        c.put8(c.sp() + 0x4c, c.r(0));
        owned<try_modern_qsort4x>(0x10768300, 0x10388bdc);
        c.set({{28, c.r(27)}, {26, count}, {31, 0}});
        for (;;) {
            c.compare(0, Int(c.r(31)), Int(c.r(26)));
            if (Int(c.r(31)) >= Int(c.r(26))) break;
            c.set(0, Word(std::int8_t(c.r(30))));
            c.compare(0, Int(c.r(0)), 3);
            if (Int(c.r(0)) >= 3) break;
            annualCandidate();
            c.set(27, c.r(27) + 4);
            c.set(31, c.r(31) + 1);
        }
        finish<26>(0x70, c.r(30));
    }
};
inline void monthlyManager(State& s, Port* p) { Selection(s, 0x103889e0, p).month(); }
inline void annualManagers(State& s, Port* p) { Selection(s, 0x10388b80, p).year(); }
} // namespace cm::aot::staff_records

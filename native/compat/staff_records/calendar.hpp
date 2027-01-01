#pragma once
#include "records.hpp"
#include "guest_register_frame.hpp"
#include "calendar_adapter.hpp"
#include "hall_of_fame_adapter.hpp"

namespace cm::aot::staff_records {
// The calendar year and a country's season have different cutoffs.
// January resets +192. The season callback consumes +196 and +200.
struct Calendar : Method {
    using Method::Method;
    bool more(unsigned count, unsigned index) {
        c.set(3, c.u32(c.r(count)));
        c.set(0, c.r(3) + Records::slots);
        c.compare(0, Int(c.r(index)), Int(c.r(0)));
        return Int(c.r(index)) < Int(c.r(0));
    }

    bool sameMonth() {
        owned<try_modern_calendar>(0x10718360, 0x103868ec);
        c.set(0, c.u16(records.address + Records::month));
        c.set(3, Word(std::int8_t(c.r(3))));
        c.compare(0, Int(c.r(0)), Int(c.r(3)));
        if (c.r(0) != c.r(3)) return false;
        c.set(3, c.u16(records.address + Records::year));
        c.set(0, c.u16(c.r(26) + 2));
        c.compare_logical(0, c.r(3), c.r(0));
        return c.r(3) == c.r(0);
    }
    void changeMonth() {
        c.set(3, records.address);
        owned<try_modern_staff_records>(0x103869a0, 0x10386914);
        c.set(3, c.r(26));
        owned<try_modern_calendar>(0x10718360, 0x1038691c);
        c.set(0, Word(std::int8_t(c.r(3))));
        c.put16(records.address + Records::month, c.r(0));
        c.set(0, c.u16(c.r(26) + 2));
        c.put16(records.address + Records::year, c.r(0));
    }
    void year() {
        c.set(26, c.u32(records.address + Records::totals));
        c.set({{27, 0}, {31, 0}});
        while (more(30, 27)) {
            c.set(0, c.u32(c.r(26) + 140));
            c.compare(0, Int(c.r(0)), -1);
            if (c.r(0) != Word(-1)) {
                c.set(0, c.r(0) * 112);
                c.set(4, c.u32(c.r(29)));
                c.set(3, c.u32(c.r(28)));
                c.set(5, c.u32(c.r(26) + 192));
                c.set(4, c.r(4) + c.r(0));
                owned<try_modern_hall_of_fame>(0x101409c0, 0x10386970);
            }
            c.put32(c.r(26) + 192, 0);
            c.set({{27, c.r(27) + 1}, {26, c.r(26) + Records::stride}});
        }
    }
    void daily() {
        save<26>();
        c.set({{26, c.r(4)}, {27, records.address}});
        c.set(28, c.toc(-0x7414));
        c.set(3, c.r(26));
        c.set(29, c.toc(-0x7be0));
        c.set(30, c.toc(-0x79f4));
        push(0x50);
        if (!sameMonth()) changeMonth();
        c.set(0, Word(c.i16(c.r(26))));
        c.compare(0, Int(c.r(0)), 0);
        if (!c.r(0)) year();
        finish<26>(0x50, c.r(3));
    }

    bool season() {
        c.set(5, c.u32(c.r(25) + 4));
        c.compare_logical(0, c.r(5), 0);
        if (c.r(5)) {
            c.set(4, c.toc(-0x7a70));
            c.set(5, c.u32(c.r(5) + 8));
            c.set(0, c.u32(c.r(4)));
            c.compare(0, Int(c.r(5)), Int(c.r(0)));
            if (c.r(5) == c.r(0)) return true;
        }
        c.set(0, c.u32(c.r(25)));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0);
    }

    void publish(Word points, Word key, Word back) {
        c.set(3, c.u32(c.r(25)));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(0, Word(c.i8(c.r(3) + 288)));
            record(c.r(0));
            if (c.r(0)) {
                c.set(0, c.u32(c.r(28) + 140));
                c.set(5, c.r(26));
                c.set(4, c.u32(c.r(30)));
                c.set(0, c.r(0) * 112);
                c.set(3, c.u32(c.r(29)));
                c.set(6, c.u32(c.r(28) + points));
                c.set(4, c.r(4) + c.r(0));
                owned<try_modern_hall_of_fame>(0x10140a90, back);
            }
        }
        c.set({{3, 0}, {0, Word(-1)}});
        c.put32(c.r(28) + points, 0);
        c.put32(c.r(28) + key, Word(-1));
    }
    bool matches(Word field) {
        c.set(0, c.u32(c.r(28) + field));
        c.compare(0, Int(c.r(0)), Int(c.r(26)));
        return c.r(0) == c.r(26);
    }
    // No writes or calls between nonmatching rows. A single certified
    // span covers both keys and the last row. Discard it before calling
    // the ranking service, which can change the count or a later key.
    bool skipOtherCountries() {
        const Word key = c.r(26), remaining = c.r(0) - c.r(27);
        if (key == Word(-1) || remaining > UINT32_MAX / Records::stride) return false;
        const auto* rows = GuestRegisterFrame::readable_span(c.s.memory, c.r(28), remaining * Records::stride);
        if (!rows) return false;
        Word skipped = 0;
        while (skipped < remaining) {
            const auto* row = rows + skipped * Records::stride;
            if (read_be<4>(row + 204) == key || read_be<4>(row + 208) == key) break;
            ++skipped;
        }
        c.set(27, c.r(27) + skipped);
        c.set(28, c.r(28) + skipped * Records::stride);
        return skipped == remaining;
    }
    void country() {
        c.set(4, c.u32(c.r(25)));
        c.compare_logical(0, c.r(4), 0);
        c.set(26, c.r(4) ? c.u32(c.r(4) + 104) : Word(-1));
        c.set(28, c.u32(records.address + Records::totals));
        c.set(27, 0);
        while (more(31, 27)) {
            if (skipOtherCountries()) continue;
            if (matches(204)) {
                // When both jobs are in this country, add the national
                // team score to the club score before the one submission.
                if (matches(208)) {
                    c.set(5, c.u32(c.r(28) + 196));
                    c.set(3, Word(-1));
                    c.set(4, c.u32(c.r(28) + 200));
                    c.set({{0, 0}, {4, c.r(5) + c.r(4)}});
                    c.put32(c.r(28) + 196, c.r(4));
                    c.put32(c.r(28) + 208, c.r(3));
                    c.put32(c.r(28) + 200, 0);
                }
                publish(196, 204, 0x103862c0);
            } else if (matches(208)) publish(200, 208, 0x10386318);
            c.set({{27, c.r(27) + 1}, {28, c.r(28) + Records::stride}});
        }
    }
    void annual() {
        save<25>();
        c.set(29, c.toc(-0x7414));
        c.set(25, c.r(4));
        c.set(30, c.toc(-0x7be0));
        c.set(31, c.toc(-0x79f4));
        push(0x60);
        if (season()) country();
        finish<25>(0x60, c.r(3));
    }
};
inline void calendar(State& s, Port* p) { Calendar(s, 0x103868c0, p).daily(); }
inline void totals(State& s, Port* p) { Calendar(s, 0x103861e0, p).annual(); }
} // namespace cm::aot::staff_records

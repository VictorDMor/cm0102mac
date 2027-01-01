#pragma once
#include "records.hpp"
#include "guest_register_frame.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::staff_records {
struct Reset : Method {
    using Method::Method;

    void clear(Word back) {
        auto& s = c.s;
        c.set({{3, c.r(31)}, {4, 0}, {5, Records::stride}});
        service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
            s.memory_primitives_observer);
        c.set(0, Word(-1));
        for (Word offset : {140, 204, 208, 80, 100, 120}) c.put32(c.r(31) + offset, c.r(0));
        restore<31>(0x40);
    }

    void nonPlayer() {
        save<32>();
        spill(31);
        c.set(5, Records::stride);
        push(0x40);
        c.set(0, c.u32(c.r(4)));
        c.set(4, 0);
        c.set(3, c.u32(records.address + Records::totals));
        c.set(0, c.r(0) * Records::stride);
        c.set(31, c.r(3) + c.r(0));
        clear(0x10388dc0);
    }

    void human() {
        save<32>();
        spill(31);
        c.set(5, c.toc(-0x7be4));
        push(0x40);
        c.set(0, c.u32(c.r(4)));
        c.set(4, c.u32(c.r(5)));
        c.set(5, c.r(4) - Records::slots);
        c.compare(0, Int(c.r(0)), Int(c.r(5)));
        if (Int(c.r(0)) >= Int(c.r(5))) {
            c.compare(0, Int(c.r(0)), Int(c.r(4)));
            if (Int(c.r(0)) < Int(c.r(4))) {
                c.set(4, c.toc(-0x79f4));
                c.set(0, c.r(0) - c.r(5));
                c.set(5, c.u32(records.address + Records::totals));
                c.set(3, c.u32(c.r(4)));
                c.set(0, (c.r(3) + c.r(0)) * Records::stride);
                c.set(31, c.r(5) + c.r(0));
            }
        }
        // Both callers pass human slots. Outside that range the
        // original still clears a row at the incoming value of r31.
        clear(0x10388e4c);
    }

    // The unrolled pass and remainder have distinct CTR and CR effects.
    void groups(Word remaining, Word width) {
        c.s.wr<4>(guest::reg::ctr, remaining);
        // The two adjacent counters are the only stores and no
        // callbacks occur between them on a certified, unobserved span.
        const Word count = remaining * width;
        if (count && count <= UINT32_MAX / Records::stride) {
            const Word bytes = count * Records::stride;
            if (auto* rows = GuestRegisterFrame::writable_span(c.s.memory, c.r(6), bytes)) {
                for (Word i = 0; i < count; ++i)
                    write_be<8>(rows + i * Records::stride + 212, 0);
                c.set(6, c.r(6) + bytes);
                c.s.wr<4>(guest::reg::ctr, 0);
                return;
            }
        }
        while (remaining) {
            for (Word i = 0; i < width; ++i) {
                const auto row = c.r(6) + i * Records::stride;
                c.put32(row + 212, 0);
                c.put32(row + 216, 0);
            }
            c.set(6, c.r(6) + width * Records::stride);
            c.s.wr<4>(guest::reg::ctr, --remaining);
        }
    }
    void month() {
        c.set({{5, c.toc(-0x79f4)}, {4, 0}});
        c.set(6, c.u32(records.address + Records::totals));
        c.set(3, c.u32(c.r(5)));
        const auto count = c.r(3) + Records::slots;
        c.s.wr<1>(guest::reg::xer_ca, count < c.r(3));
        c.set(0, count);
        record(count);
        c.set(3, count);
        if (Int(count) > 0) {
            c.set(0, count / 8);
            record(c.r(0));
            groups(c.r(0), 8);
            if (c.r(0)) {
                c.set(3, count % 8);
                record(c.r(3));
            }
            if (c.r(3)) groups(c.r(3), 1);
        }
        c.finish();
    }
};

inline void resetNonPlayer(State& s, Port* p) { Reset(s, 0x10388d90, p).nonPlayer(); }
inline void resetHuman(State& s, Port* p) { Reset(s, 0x10388df0, p).human(); }
inline void clearMonth(State& s, Port* p) { Reset(s, 0x103869a0, p).month(); }
} // namespace cm::aot::staff_records

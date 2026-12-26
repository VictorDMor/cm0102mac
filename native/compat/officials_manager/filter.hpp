#pragma once
#include "call.hpp"

namespace cm::aot::officials_manager::pools {
// The mask belongs to the caller until the groups and the final table
// of match duties have been allocated.
struct Filter {
    Call& call;
    guest::Cpu& c;

    void mark() const {
        c.set(3, c.u32(c.r(26)));
        c.set(4, 1);
        call.heap<0x10775200>(0x102d1668);
        c.set(4, c.u32(c.r(25)));
        c.set({{29, c.r(3)}, {17, 0}, {7, 0}});
        c.set(6, c.u32(Official{c.r(4)}.nation()));
        c.set(5, 0);
        for (;;) {
            c.set(0, c.u32(c.r(26)));
            c.compare(0, Signed(c.r(5)), Signed(c.r(0)));
            if (Signed(c.r(5)) >= Signed(c.r(0))) break;
            const Nation nation{c.u32(Official{c.r(4)}.nation())};
            c.set(3, nation.at);
            c.compare_logical(0, nation.at, c.r(6));
            if (nation.at != c.r(6)) {
                c.set({{7, 0}, {6, nation.at}});
            } else if (!call.present(nation.at)) {
                c.set(0, 0);
                c.put8(c.r(29) + c.r(5), 0);
            } else {
                const auto large = c.i8(nation.at + 288);
                c.set(0, large);
                call.record(large);
                c.compare(0, Signed(c.r(7)), large ? 60 : 5);
                const bool keep = rules::keep_official(Signed(c.r(7)), large);
                c.set(0, keep);
                if (keep) c.set(17, c.r(17) + 1);
                c.put8(c.r(29) + c.r(5), keep);
                c.set(7, c.r(7) + 1);
            }
            c.set({{5, c.r(5) + 1}, {4, c.r(4) + Official::bytes}});
        }
    }

    // The database assignments never copy padding at offsets 33..35
    // or 43. Year precedes day, including when the rows overlap.
    void copy(Word from, Word to) const {
        for (Word field = 0; field <= 16; field += 4) {
            c.set(0, c.u32(from + field));
            c.put32(to + field, c.r(0));
        }
        for (Word field : {20, 22, 24, 26, 30, 28}) {
            c.set(0, field == 30 ? c.u16(from + field) : c.i16(from + field));
            c.put16(to + field, c.r(0));
        }
        for (Word field : {32, 36, 37, 38, 39, 40, 41, 42}) {
            c.set(0, c.u8(from + field));
            c.put8(to + field, c.r(0));
        }
    }
    void compact() const {
        c.set({{3, c.r(17)}, {4, Official::bytes}});
        call.heap<0x10775200>(0x102d1728);
        c.set({{6, 0}, {16, c.r(3)}, {5, 0}, {8, c.r(29)}, {7, 0}});
        for (;;) {
            c.set(0, c.u32(c.r(26)));
            c.compare(0, Signed(c.r(6)), Signed(c.r(0)));
            if (Signed(c.r(6)) >= Signed(c.r(0))) break;
            c.set(0, c.i8(c.r(8)));
            call.record(c.r(0));
            if (c.r(0)) {
                c.set(0, c.u32(c.r(25)));
                c.set({{3, c.r(16) + c.r(7)}, {7, c.r(7) + Official::bytes}, {4, c.r(0) + c.r(5)}});
                copy(c.r(4), c.r(3));
            }
            c.set({{5, c.r(5) + Official::bytes}, {6, c.r(6) + 1}, {8, c.r(8) + 1}});
        }
        c.set(3, c.u32(c.r(25)));
        call.heap<0x10775170>(0x102d1814);
        c.set(0, c.u32(c.r(22)));
        c.put32(c.r(25), c.r(16));
        c.set(3, c.r(0) * Group::bytes);
        c.put32(c.r(26), c.r(17));
    }

    void run() const {
        call.invoke(entry::initialize_officials, 0x102d1648);
        c.set(3, c.u32(c.r(25)));
        c.set(5, Official::bytes);
        c.set(4, c.u32(c.r(26)));
        c.set(6, c.toc(-0x50d4));
        call.sort(0x102d165c);
        mark();
        compact();
    }
};
} // namespace cm::aot::officials_manager::pools

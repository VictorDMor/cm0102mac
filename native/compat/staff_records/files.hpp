#pragma once
#include "records.hpp"

namespace cm::aot::staff_records {
struct History : Method {
    using Method::Method;

    // The four low bits select groups of fifty events. A zero mask
    // skips filtering, even for codes above 199. A nonzero mask with
    // all four low bits clear removes everything.
    bool keep(Word type) {
        c.compare(0, Int(c.r(30)), 0);
        c.set(3, 0);
        for (Word group = 0; group < 4; ++group) {
            if (group) {
                c.set(0, c.r(31) & (1u << group));
                record(c.r(0));
            }
            if (!group ? c.r(30) : c.r(0)) {
                c.set(0, c.u8(type));
                const Word first = group * 50;
                if (group) c.compare_logical(0, c.r(0), first);
                if (c.r(0) >= first) {
                    c.compare_logical(0, c.r(0), first + 49);
                    if (c.r(0) <= first + 49) c.set(3, 1);
                }
            }
            c.set(0, c.r(3));
            record(c.r(0));
            if (c.r(0)) return true;
        }
        return false;
    }

    template<bool Club> void read() {
        constexpr Word start = Club ? 0x10386be0 : 0x10386a40;
        save<32>();
        spill(31);
        c.compare_logical(0, c.r(4), 0);
        c.set(31, c.r(5));
        spill(30);
        c.set(30, c.toc(-0x4d94));
        spill(29);
        c.set(29, c.toc(-0x7ba8));
        push(0x70);
        if (!c.r(4)) {
            alert(30, 29, {Club ? 0xad7u : 0xa74u, 0x40, 0x38, start + 0x44});
            stop(4, true);
            return restore<29>(0x70);
        }
        c.set(0, c.u32(c.r(4)));
        c.set(4, c.u32(records.index(Club)));
        c.set(0, c.r(0) * 8);
        c.set(3, c.u32(records.stream(Club)));
        c.set(5, c.r(4) + c.r(0));
        c.set(4, c.u32(c.r(5)));
        c.set(5, c.u32(c.r(5) + 4));
        owned<try_modern_file_llist>(0x10749fd0, start + 0xa8);
        c.compare(0, Int(c.r(31)), 0);
        c.set(29, c.r(3));
        if (c.r(31)) {
            c.compare_logical(0, c.r(29), 0);
            if (c.r(29)) {
                c.set(0, c.u32(c.r(29) + 4));
                c.set(30, c.r(31) & 1);
                c.put32(c.r(29) + 12, c.r(0));
                for (;;) {
                    c.set(3, c.r(29));
                    owned<try_modern_record_list>(0x10738e00, start + 0x178);
                    c.set(4, c.r(3));
                    record(c.r(4));
                    if (!c.r(4)) break;
                    if (keep(c.r(4) + (Club ? 8 : 12))) continue;
                    c.set(3, c.r(29));
                    owned<try_modern_record_list>(0x10738e60, start + 0x170);
                }
            }
        }
        restore<29>(0x70, c.r(29));
    }

    template<bool Club> void append() {
        constexpr Word start = Club ? 0x10388920 : 0x10388860;
        save<32>();
        spill(31);
        c.compare_logical(0, c.r(4), 0);
        c.set(31, c.toc(-0x4d94));
        spill(30);
        c.set(30, c.toc(-0x7ba8));
        push(0x70);
        if (c.r(4)) c.compare_logical(0, c.r(5), 0);
        if (c.r(4) && c.r(5)) {
            c.set(0, c.u32(c.r(4)));
            c.set(6, c.r(5));
            c.set(4, c.u32(records.index(Club)));
            c.set(0, c.r(0) * 8);
            c.set(3, c.u32(records.stream(Club)));
            c.set(4, c.r(4) + c.r(0));
            c.set(5, c.r(4) + 4);
            owned<try_modern_file_llist>(0x10748ce0, start + 0xa4);
        } else {
            alert(31, 30, {Club ? 0x102cu : 0x1010u, 0x40, 0x38, start + 0x44});
            stop(3, false);
        }
        restore<30>(0x70);
    }

    void detach() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x4d94));
        spill(30);
        c.set(30, c.toc(-0x7ba8));
        spill(29);
        c.set(29, c.r(4));
        record(c.r(29));
        spill(28);
        c.set(28, records.address);
        push(0x70);
        if (!c.r(29)) {
            alert(31, 30, {0x10ab, 0x40, 0x38, 0x10388d08});
            c.set({{4, c.toc(-0x7bac)}, {0, 0}, {3, Word(-1)}});
            c.put8(c.r(4), 0);
            owned<try_modern_main_program>(0x1076f7d0, 0x10388d4c);
        }
        c.set(0, c.u32(c.r(29)));
        c.set(4, c.u32(c.r(28) + Records::staffIndex));
        c.set(0, c.r(0) * 8);
        c.set(3, c.u32(c.r(28)));
        c.set(4, c.r(4) + c.r(0));
        c.set(5, c.r(4) + 4);
        owned<try_modern_file_llist>(0x10749fc0, 0x10388d68);
        restore<28>(0x70);
    }
};

inline void readStaff(State& s, Port* p) { History(s, 0x10386a40, p).read<false>(); }
inline void readClubs(State& s, Port* p) { History(s, 0x10386be0, p).read<true>(); }
inline void appendStaff(State& s, Port* p) { History(s, 0x10388860, p).append<false>(); }
inline void appendClub(State& s, Port* p) { History(s, 0x10388920, p).append<true>(); }
inline void detach(State& s, Port* p) { History(s, 0x10388cc0, p).detach(); }
} // namespace cm::aot::staff_records

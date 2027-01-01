#pragma once
#include "records.hpp"
#include "stdlib_core_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::staff_records {
// staff records.dat contains the manager table, two arrays of file
// offsets and the month/year stamps. Only a successful transfer closes
// the member. A failed write returns the last dialog's result.
template<bool Read> struct Archive : Method {
    using Method::Method;
    static constexpr unsigned first = Read ? 21 : 25, pool = Read ? 31 : 30;
    static constexpr unsigned running = Read ? 29 : 31, message = Read ? 30 : 28;
    static constexpr unsigned staff = Read ? 28 : 27, clubs = Read ? 27 : 26;
    static constexpr Word frame = Read ? 0x190 : 0x150;
    Word handle() const { return c.sp() + 0x38; }
    void start() {
        save<first>();
        c.set(Read ? 24 : 25, records.address);
        c.set(pool, c.toc(-0x4d94));
        c.set(3, c.r(4));
        if constexpr (Read) {
            c.set(26, c.toc(-0x7b74));
            c.set(27, c.toc(-0x7b50));
            c.set(4, c.r(pool) + 0xedb);
            c.set(28, c.toc(-0x7be4));
            c.set(5, 0);
            c.set(29, c.toc(-0x7bac));
            c.set(6, 22);
            c.set(30, c.toc(-0x7ba8));
            c.set(7, 4);
            c.set(22, c.toc(-0x79f4));
        } else {
            c.set(26, c.toc(-0x7b50));
            c.set(27, c.toc(-0x7be4));
            c.set(4, c.r(pool) + 0xedb);
            c.set(31, c.toc(-0x7bac));
            c.set(5, 1);
            c.set(28, c.toc(-0x7ba8));
            c.set(6, 22);
            c.set(29, c.toc(-0x79f4));
            c.set(7, 4);
        }
        push(frame);
    }
    bool failure(compat::AlertSite site) {
        alert(pool, message, site);
        c.set(0, 0);
        if constexpr (Read) c.set(3, 0);
        c.put8(c.r(running), 0);
        return false;
    }
    bool open() {
        owned<try_modern_zipdir>(0x107475b0, Read ? 0x10388ec8 : 0x103892b4);
        c.compare_logical(0, c.r(3), 0);
        c.put32(handle(), c.r(3));
        if (c.r(3)) return true;
        if constexpr (Read) return failure({0x1103, 0x134, 0x6c, 0x10388eec});
        return failure({0x1155, 0x10c, 0x64, 0x103892d8});
    }
    void transfer(Word back) { owned<try_modern_zipdir>(Read ? 0x10747a80 : 0x10747cc0, back); }
    bool writeManagers() {
        c.set(5, c.u32(c.r(29)));
        c.set(6, c.r(3));
        c.set(3, c.u32(records.address + Records::totals));
        c.set({{4, Records::stride}, {5, c.r(5) + Records::slots}});
        transfer(0x1038932c);
        c.set(4, c.u32(c.r(29)));
        c.set(0, c.r(4) + Records::slots);
        c.compare(0, Int(c.r(0)), Int(c.r(3)));
        return c.r(0) == c.r(3) || failure({0x115d, 0xec, 0x5c, 0x10389354});
    }
    bool readManagers() {
        c.set({{3, 0x40000}, {25, 0}, {23, 254001}, {21, 0}});
        for (;;) {
            c.set(3, c.u32(c.r(22)));
            c.set(0, c.r(3) + Records::slots);
            c.compare(0, Int(c.r(25)), Int(c.r(0)));
            if (Int(c.r(25)) >= Int(c.r(0))) return true;
            // The version string is parsed separately for every manager.
            c.set(3, c.u32(c.r(26)));
            owned<try_modern_stdlib_core>(0x10775550, 0x10388f4c);
            c.compare(0, Int(c.r(3)), Int(c.r(23)));
            const bool legacy = Int(c.r(3)) < Int(c.r(23));
            c.set(0, c.u32(records.address + Records::totals));
            c.set(4, legacy ? 216 : 220);
            c.set(6, c.u32(handle()));
            c.set({{5, 1}, {3, c.r(0) + c.r(21)}});
            transfer(legacy ? 0x10388f6c : 0x10388ff8);
            c.compare(0, Int(c.r(3)), 1);
            if (c.r(3) != 1) {
                if (legacy) return failure({0x1110, 0x114, 0x64, 0x10388f8c});
                return failure({0x111c, 0xf4, 0x5c, 0x10389018});
            }
            if (legacy) {
                c.set(3, c.u32(records.address + Records::totals));
                c.set({{0, c.r(21) + 216}, {4, 0}});
                c.put32(c.r(3) + c.r(0), 0);
            }
            c.set(21, c.r(21) + Records::stride);
            c.set(25, c.r(25) + 1);
        }
    }
    bool index(bool club) {
        const auto count = club ? clubs : staff;
        c.set(3, c.u32(records.index(club)));
        c.set(4, 8);
        c.set(5, c.u32(c.r(count)));
        c.set(6, c.u32(handle()));
        transfer(Read ? (club ? 0x103890fc : 0x10389084) : (club ? 0x10389418 : 0x103893a4));
        c.set(0, c.u32(c.r(count)));
        c.compare(0, Int(c.r(0)), Int(c.r(3)));
        if (c.r(0) == c.r(3)) return true;
        if constexpr (Read)
            return club ? failure({0x112d, 0xb4, 0x4c, 0x10389120}) : failure({0x1126, 0xd4, 0x54, 0x103890a8});
        return club ? failure({0x116d, 0xac, 0x4c, 0x1038943c}) : failure({0x1165, 0xcc, 0x54, 0x103893c8});
    }
    bool stamp(bool year) {
        c.set(6, c.u32(handle()));
        c.set({{3, records.address + (year ? Records::year : Records::month)}, {4, 2}, {5, 1}});
        transfer(Read ? (year ? 0x103891e8 : 0x10389174) : (year ? 0x103894fc : 0x1038948c));
        c.compare(0, Int(c.r(3)), 1);
        if (c.r(3) == 1) return true;
        if constexpr (Read)
            return year ? failure({0x113b, 0x74, 0x3c, 0x10389208}) : failure({0x1134, 0x94, 0x44, 0x10389194});
        return year ? failure({0x117b, 0x6c, 0x3c, 0x1038951c}) : failure({0x1174, 0x8c, 0x44, 0x103894ac});
    }
    void run() {
        start();
        if (open() && (Read ? readManagers() : writeManagers()) && index(false) && index(true) &&
            stamp(false) && stamp(true)) {
            c.set(3, handle());
            owned<try_modern_zipdir>(0x10747900, Read ? 0x10389250 : 0x10389560);
            if constexpr (Read) c.set(3, 1);
        }
        finish<first>(frame, c.r(3));
    }
};
inline void load(State& s, Port* p) { Archive<true>(s, 0x10388e80, p).run(); }
inline void save(State& s, Port* p) { Archive<false>(s, 0x10389270, p).run(); }
} // namespace cm::aot::staff_records

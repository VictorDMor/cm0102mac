#pragma once
#include "results.hpp"

namespace cm::aot::player_search {
struct Refresh : Results {
    using Results::Results;

    bool acceptsStatus(Word person) {
        const Word status = keep(3, c.u8(person + 98));
        c.compare(0, status, 1);
        if (status == 1) return false;
        const Word shifted = keep(0, (status - 2) & 255);
        c.compare_logical(0, shifted, 1);
        return shifted > 1;
    }
    bool stillValid(Assignment a, Result row) {
        const Int id = keep(4, c.u32(row.person()));
        c.compare(0, id, 0);
        Word person = 0;
        if (id >= 0) {
            const Int limit = keep(0, keep(3, c.u32(c.r(31))) - 16);
            c.compare(0, id, limit);
            if (id < limit) {
                const Word offset = keep(0, Word(id) * 112);
                person = keep(3, c.u32(c.r(30))) + offset;
            }
        }
        if (!present(keep(25, person))) return false;
        c.set(4, c.u32(row.base));
        c.set(3, person);
        c.set(5, c.u32(row.base + 4));
        c.set(7, row.birth());
        c.set(6, c.u32(row.base + 8));
        if (!flag(invoke<0x100cbde0>(0x102efd68))) return false;

        const Word scope = keep(3, c.u8(a.scope()));
        c.compare(0, scope, 3);
        if (scope != 3 && !present(keep(0, c.u32(person + 20)))) return false;
        c.compare(0, Int(keep(0, std::int8_t(scope))), 3);
        if (scope == 3 && (!present(keep(0, c.u32(person + 28))) || !acceptsStatus(person))) return false;
        const Word manager = keep(3, c.u32(c.r(28)));
        const Int changed = keep(0, std::int8_t(invoke<0x102de3c0>(0x102efdc8, {manager, person})));
        c.compare(0, changed, 2);
        return changed != 2;
    }

    // Rebinding scans the entire database, including the final sixteen
    // entries excluded from the fast check. Reload the table across calls.
    bool matches(Assignment a, Result row, Word offset) {
        const Word base = keep(0, c.u32(c.r(30)));
        c.set(7, row.birth());
        c.set(4, c.u32(row.base));
        c.set(5, c.u32(row.base + 4));
        c.set(3, base + offset);
        c.set(6, c.u32(row.base + 8));
        if (!flag(invoke<0x100cbde0>(0x102efe08))) return false;
        const Word scope = keep(4, c.u8(a.scope()));
        c.compare(0, scope, 3);
        if (scope != 3) {
            const Word current = keep(3, c.u32(c.r(30)));
            const Word at = keep(0, offset + 20);
            if (!present(keep(0, c.u32(current + at)))) return false;
        }
        c.compare(0, Int(keep(0, std::int8_t(scope))), 3);
        if (scope == 3) {
            const Word person = keep(3, keep(0, c.u32(c.r(30))) + offset);
            if (!present(keep(0, c.u32(person + 28))) || !acceptsStatus(person)) return false;
        }
        const Word staff = keep(0, c.u32(c.r(30)));
        const Word manager = keep(3, c.u32(c.r(28)));
        const Int status = keep(0, std::int8_t(invoke<0x102de3c0>(0x102efe7c, {manager, staff + offset})));
        c.compare(0, status, 2);
        return status != 2;
    }
    bool rebind(Assignment a, Result row, Word search) {
        const bool retry = flag(search);
        Word found = keep(23, 0);
        if (retry) {
            c.set({{25, 0}, {27, 0}});
            for (Word id = 0, offset = 0; ; ++id, offset += 112) {
                const Int count = keep(0, c.u32(c.r(31)));
                c.compare(0, Int(id), count);
                if (Int(id) >= count || flag(found)) break;
                if (matches(a, row, offset)) {
                    c.put32(row.person(), id);
                    found = keep(23, 1);
                }
                c.set({{27, offset + 112}, {25, id + 1}});
            }
        }
        return flag(found);
    }
    void run(Assignment a, Word search) {
        const Word count = keep(0, c.u32(a.count()));
        c.compare(0, Int(count), 0);
        if (!count) return;
        Word index = keep(26, 0);
        for (;;) {
            const Word n = keep(4, c.u32(a.count()));
            c.compare(0, Int(index), Int(n));
            if (Int(index) >= Int(n)) return order(a, n, 0x102eff88, 0x102eff94);
            const Word offset = keep(3, index * Result::size);
            const Word base = keep(4, c.u32(a.results()));
            const bool stamp = flag(search);
            const Result row{keep(24, base + offset)};
            if (stamp) row.stamp(*this, row.checked(), c.r(29));
            if (stillValid(a, row) || rebind(a, row, search)) ++index;
            else {
                const Word current = keep(3, c.u32(a.count()));
                c.set(26, index - 1);
                const Word table = keep(4, c.u32(a.results()));
                const Word tail = keep(0, (current - 1) * Result::size);
                row.replace(*this, keep(3, table + tail));
                shrink(a);
            }
            c.set(26, index);
        }
    }
};

inline void refresh(State& s, Port* port) {
    Refresh f(s, 0x102efcb0, port);
    f.save<21>();
    f.load(28, -0x7b28);
    const Assignment a{f.keep(21, f.c.r(3))};
    f.load(29, -0x7b80);
    const Word scan = f.keep(22, f.c.r(4));
    f.load(30, -0x7be0);
    f.load(31, -0x7be4);
    f.push(0x70);
    f.run(a, scan);
    f.finish<21>(0x70, 1);
}
} // namespace cm::aot::player_search

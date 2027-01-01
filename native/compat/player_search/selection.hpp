#pragma once
#include "results.hpp"
#include "history.hpp"

namespace cm::aot::player_search {
struct Selection : Setup {
    using Setup::Setup;
    Assignment list() const { return {c.r(26)}; }
    Word scratch() const { return c.r(18); }
    Word selected() const { return c.r(30); }
    Word staff() const { return c.r(21); }
    Word order() const { return c.r(29); }

    bool stale() {
        const Int type = keep(0, c.i8(list().scope()));
        c.compare(0, type, 2);
        if (type != 2) {
            c.compare(0, type, 3);
            if (type != 3) return false;
        }
        const Word n = keep(0, c.u32(list().count()));
        c.compare(0, Int(n), 0);
        if (!n) return true;
        const Word current = load(3, -0x7b80);
        c.set(4, 0);
        const Result first{keep(5, c.u32(list().results()))};
        const Word date = keep(0, c.u32(current));
        const Word flags = keep(6, c.u32(current + 4));
        const Word saved = c.sp() + 56;
        c.put32(saved, date);
        const Word year = keep(0, c.u16(first.checked() + 2));
        const Word now = keep(3, c.u16(saved + 2));
        c.put32(saved + 4, flags);
        c.compare_logical(0, now, year);
        if (year == now) {
            const Int day = keep(3, c.i16(saved));
            const Int checked = keep(0, c.i16(first.checked()));
            c.compare(0, day, checked);
            if (day == checked) c.set(4, 1);
        }
        c.compare(0, c.r(4), 0);
        return !c.r(4);
    }

    bool hasHistory(unsigned reg) {
        const Int club = keep(0, c.u32(list().club()));
        c.compare(0, club, -1);
        return club >= 0 && present(keep(reg, c.u32(list().history())));
    }
    void rebuild() {
        invoke<0x10738ca0>(0x102ece08, {c.r(27)});
        if (stale()) invoke<0x102ed730>(0x102ece7c, {list().base});
        if (hasHistory(3)) {
            invoke<0x102feb20>(0x102ece98);
            invoke<0x102efc10>(0x102ecea4, {list().base, 0});
        }
        invoke<0x102ef470>(0x102eceac, {list().base});
        c.set({{25, 0}, {31, 0}});
        c.put8(c.r(28), 0);
        c.set(30, 0);
        if (!hasHistory(0)) return;
        c.set({{18, 0}, {19, 0}});
        for (Word i = 0; i < 50; ++i) {
            const Word book = keep(3, c.u32(list().history()));
            const Word offset = keep(0, i * History::size + 4);
            const Word id = keep(0, c.u32(book + offset));
            c.compare(0, Int(id), -1);
            if (id != Word(-1)) {
                const Word delta = keep(0, id * 112);
                const Word people = keep(4, c.u32(staff()));
                invoke<0x102ed300>(0x102ecf04, {list().base, people + delta});
            }
            c.set({{18, i + 1}, {19, (i + 1) * History::size}});
            c.compare(0, i + 1, 50);
        }
    }

    bool passes(Result row) {
        const Word filter = list().base + 512;
        constexpr Word upper = 0x44aaa884, lower = 0x14140081;
        c.set({{3, 0x44ab0000}, {4, 0x14140000}, {0, upper}});
        const Word a = keep(5, c.u32(filter));
        const Word b = keep(6, c.u32(filter + 4));
        const Word difference = keep(3, b ^ lower);
        const Word changed = keep(0, (a ^ upper) | difference);
        record(changed);
        return !changed || flag(invoke<0x10318eb0>(0x102ecfec, {filter, row.base}));
    }
    void consider(Result row) {
        const Word hidden = keep(0, c.u8(row.flags()) & 1);
        record(hidden);
        if (hidden) return;
        if (passes(row)) {
            const Word first = keep(0, c.u32(row.base));
            const Result copy{keep(3, scratch() + c.r(25))};
            c.set({{30, selected() + 1}, {25, c.r(25) + Result::size}});
            c.put32(copy.base, first);
            copy.copyRest(*this, row.base, 0);
        }
        // The reported count and flag include visible rows rejected
        // by the filters. Only selected rows enter the output list.
        const Word flags = c.u8(row.flags());
        c.set(31, c.r(31) + 1);
        record(keep(0, flags & 2));
        if (!(flags & 2)) c.put8(c.r(28), keep(0, 1));
    }
    void collect() {
        const Word bytes = c.r(0) * Result::size;
        const Word allocated = keep(18, invoke<0x10775130>(0x102ecf28, {bytes}));
        record(allocated);
        if (!allocated) {
            alert(0x2d7, 0x102ecf48, 0x50, 0x40, 24, 23);
            c.set({{0, 0}, {3, Word(-1)}});
            c.put8(c.r(22), 0);
            invoke<0x1076f7d0>(0x102ecf88);
        }
        invoke<0x102efcb0>(0x102ecf94, {list().base, 0});
        c.set({{22, 0}, {19, 0}});
        for (Word i = 0; ; ++i) {
            const Int n = keep(0, c.i32(list().count()));
            c.compare(0, Int(i), n);
            if (Int(i) >= n) return;
            const Word base = keep(0, c.u32(list().results()));
            consider(Result{keep(23, base + c.r(19))});
            c.set({{19, c.r(19) + Result::size}, {22, i + 1}});
        }
    }

    void annotate(bool notes) {
        c.set({{notes ? 24u : 22u, 0}, {19, notes ? Word(-1) : 0}});
        if (notes) c.set(22, 0);
        for (Word i = 0; ; ++i) {
            c.compare(0, Int(i), Int(selected()));
            if (Int(i) >= Int(selected())) return;
            const Result row{keep(notes ? 23 : 20, scratch() + i * Result::size)};
            if (notes) {
                const Word owner = keep(3, c.u32(list().scout()));
                const Word id = keep(0, c.u32(row.person()));
                c.set(4, owner * 112);
                const Word table = keep(5, c.u32(staff()));
                const Word manager = keep(3, c.u32(c.r(20)));
                const Word offset = keep(0, id * 112);
                const Word record = invoke<0x10700840>(0x102ed158, {manager, table + owner * 112, table + offset});
                c.put8(row.base + 47, present(record) ? keep(0, c.u8(record + 276)) : c.r(19));
            } else {
                const Word table = keep(3, c.u32(staff()));
                const Word id = keep(0, c.u32(row.person()));
                c.set({{4, 0}, {5, 0}});
                const Word offset = keep(0, id * 112);
                c.put8(row.base + 46, invoke<0x10060c00>(0x102ed0fc, {table + offset}));
            }
            c.set(notes ? 22 : 19, (i + 1) * Result::size);
            c.set(notes ? 24 : 22, i + 1);
        }
    }
    void sort() {
        if (!present(order())) return;
        c.compare(0, Int(selected()), 0);
        if (!selected()) return;
        const Word clubs = load(0, -0x631c);
        c.compare_logical(0, clubs, order());
        if (clubs == order()) annotate(false);
        else {
            const Word notes = load(0, -0x6320);
            c.compare_logical(0, notes, order());
            if (notes == order()) annotate(true);
        }
        invoke<0x10768300>(0x102ed194, {scratch(), selected(), Result::size, order()});
    }
    void publish() {
        c.set({{20, 0}, {19, 0}});
        for (Word i = 0; ; ++i) {
            c.compare(0, Int(i), Int(selected()));
            if (Int(i) >= Int(selected())) break;
            invoke<0x10738d10>(0x102ed1b4, {c.r(27), scratch() + i * Result::size, Result::size});
            c.set({{19, (i + 1) * Result::size}, {20, i + 1}});
        }
        invoke<0x10775170>(0x102ed1cc, {scratch()});
    }
};

inline void selectResults(State& s, Port* port) {
    Selection f(s, 0x102ecd70, port);
    auto& c = f.c;
    f.save<18>();
    const Word output = f.keep(27, c.r(4));
    f.record(output);
    f.load(20, -0x7440);
    f.load(21, -0x7be0);
    c.set(26, c.r(3));
    f.load(22, -0x7bac);
    c.set(28, c.r(5));
    f.load(23, -0x7ba8);
    c.set(29, c.r(6));
    f.load(24, -0x5078);
    f.push(0xd0);
    if (!output) {
        f.alert(0x295, 0x102ecdc0, 0x70, 0x48, 24, 23);
        f.reject(c.r(22));
        return f.finish<18>(0xd0, 0);
    }
    f.rebuild();
    const Int n = f.keep(0, c.u32(f.list().count()));
    c.compare(0, n, 0);
    if (n) {
        f.collect();
        f.sort();
        f.publish();
    }
    f.invoke<0x102ef850>(0x102ed1d4, {f.list().base});
    f.finish<18>(0xd0, c.r(31));
}
} // namespace cm::aot::player_search

#pragma once
#include "results.hpp"

namespace cm::aot::player_search {
struct Insertion : Results {
    using Results::Results;

    void note(Result row, Word back) {
        const Word record = invoke<0x10700840>(back);
        const Word status = present(record) ? c.u8(record + 276) : Word(-1);
        c.put8(row.base + 47, keep(0, status));
    }
    void clearScores(Result row) {
        c.put32(row.base + 36, 0);
        c.put32(row.base + 40, 0);
        c.put8(row.base + 44, 0);
        c.put8(row.base + 45, 0);
        // Byte 46 comes from the stack image and is copied to results.
    }
    Word search(Assignment a, Result row, Word compare, Word back) {
        const Word n = keep(5, c.u32(a.count()));
        c.compare(0, Int(n), 0);
        if (!n) return 0;
        const Word items = keep(4, c.u32(a.results()));
        const Word found = invoke<0x10775600>(back, {row.base, items, n, Result::size, compare});
        present(found);
        return found;
    }
    bool reserve(Assignment a, Word back) {
        const Word count = keep(0, c.u32(a.count()));
        const Word capacity = keep(3, c.u32(a.capacity()));
        c.compare(0, Int(count), Int(capacity));
        if (count != capacity) return true;
        c.put32(a.capacity(), keep(0, capacity + 250));
        const Word updated = keep(0, c.u32(a.capacity()));
        const Word current = keep(3, c.u32(a.results()));
        c.put32(a.results(), invoke<0x107751b0>(back, {current, updated * Result::size}));
        return present(keep(0, c.u32(a.results())));
    }
    void failed(Word running, Word back) {
        c.set({{0, 0}, {3, Word(-1)}});
        c.put8(running, 0);
        invoke<0x1076f7d0>(back);
    }
    void append(Assignment a, Result row, Word compare = 0, Word back = 0) {
        const Word n = keep(0, c.u32(a.count()));
        if (back) c.set(6, compare);
        const Word base = keep(4, c.u32(a.results()));
        if (back) c.set(5, Result::size);
        const Word offset = keep(3, n * Result::size);
        const Word id = keep(0, c.u32(row.base));
        const Result dest{keep(3, base + offset)};
        c.put32(dest.base, id);
        dest.copyRest(*this, row.base, 0);
        const Word count = keep(3, c.u32(a.count()));
        c.put32(a.count(), keep(0, count + 1));
        if (!back) return;
        c.set(3, c.u32(a.results()));
        c.set(4, c.u32(a.count()));
        invoke<0x10768300>(back);
    }
};

inline void addPerson(State& s, Port* port) {
    Insertion f(s, 0x102ed300, port);
    auto& c = f.c;
    f.save<27>();
    const Word today = f.load(29, -0x7b80);
    const Assignment a{f.keep(27, c.r(3))};
    f.load(30, -0x7ba8);
    const Word person = f.keep(28, c.r(4));
    f.load(31, -0x5078);
    f.push(0xb0);
    const Result row{c.sp() + 0x60};
    f.invoke<0x10715880>(0x102ed32c, {row.birth()});
    f.invoke<0x10715880>(0x102ed334, {row.checked()});
    if (!f.present(person)) {
        f.alert(0x364, 0x102ed354);
        f.reject(f.load(4, -0x7bac));
    } else {
        f.invoke<0x1030d6e0>(0x102ed3a4, {person, row.base});
        const Word leap = f.keep(4, c.u8(today + 4));
        c.set(0, 0);
        const Word year = f.keep(3, c.u16(today + 2));
        c.set(5, person);
        const Word day = f.keep(6, c.i16(today));
        c.put16(row.checked() + 2, year);
        const Word staff = f.load(3, -0x7be0);
        c.put16(row.checked(), day);
        const Word notes = f.load(6, -0x7440);
        c.put8(row.checked() + 4, leap);
        const Word table = f.keep(4, c.u32(staff));
        c.put8(row.flags(), 0);
        c.set(3, c.u32(notes));
        f.clearScores(row);
        const Word offset = f.keep(0, c.u32(a.scout()) * 112);
        c.set(4, table + offset);
        f.note(row, 0x102ed3f8);
        f.invoke<0x102ed440>(0x102ed420, {a.base, row.base});
    }
    f.finish<27>(0xb0, c.r(3));
}

inline void putResult(State& s, Port* port) {
    Insertion f(s, 0x102ed440, port);
    auto& c = f.c;
    f.save<26>();
    const Result row{f.keep(30, c.r(4))};
    f.record(row.base);
    const Word compare = f.load(31, -0x5080);
    const Word running = f.load(26, -0x7bac);
    const Assignment a{f.keep(29, c.r(3))};
    f.load(27, -0x7ba8);
    f.load(28, -0x5078);
    f.push(0xa0);
    if (!row.base) {
        f.alert(0x38f, 0x102ed484, 0x68, 0x40, 28, 27);
        f.reject(running);
        return f.finish<26>(0xa0, 0);
    }
    if (const Word existing = f.search(a, row, compare, 0x102ed4e4)) {
        Result{existing}.replace(f, row.base, 4, true);
    } else {
        if (!f.reserve(a, 0x102ed5ac)) {
            f.alert(0x3b0, 0x102ed5d4, 0x48, 0x38, 28, 27);
            f.failed(running, 0x102ed614);
        }
        const Word scout = f.keep(3, c.u32(a.scout()));
        const Word id = f.keep(0, c.u32(row.person()));
        const Word cell = f.load(5, -0x7be0);
        c.set(4, scout * 112);
        const Word notes = f.load(3, -0x7440);
        const Word staff = f.keep(5, c.u32(cell));
        const Word offset = f.keep(0, id * 112);
        const Word note = f.invoke<0x10700840>(0x102ed640, {c.u32(notes), staff + scout * 112, staff + offset});
        if (!f.present(note)) c.put8(row.base + 47, f.keep(0, -1));
        f.append(a, row, compare, 0x102ed708);
        c.set(0, 0);
    }
    c.set(3, 1);
    c.put8(a.base + 0x2ac, 0);
    f.finish<26>(0xa0, 1);
}
} // namespace cm::aot::player_search

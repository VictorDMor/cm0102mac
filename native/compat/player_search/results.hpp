#pragma once
#include "assignment.hpp"

namespace cm::aot::player_search {
struct Result {
    Word base;
    static constexpr Word size = 48;
    Word person() const { return base + 12; }
    Word birth() const { return base + 16; }
    Word checked() const { return base + 24; }
    Word flags() const { return base + 32; }
    void stamp(Search& f, Word dest, Word source, unsigned reg = 0) const {
        auto& c = f.c;
        c.put16(dest + 2, f.keep(reg, c.u16(source + 2)));
        c.put16(dest, f.keep(reg, c.i16(source)));
        c.put8(dest + 4, f.keep(reg, c.u8(source + 4)));
    }
    void replace(Search& f, Word from, unsigned reg = 0, bool update = false) const {
        // Assignment copies both dates field by field, preserving all
        // padding in the destination, even if replacing the row itself.
        auto& c = f.c;
        const Word first = f.keep(reg, c.u32(from));
        if (update) c.set(0, 0);
        c.put32(base, first);
        copyRest(f, from, reg);
    }
    void copyRest(Search& f, Word from, unsigned reg) const {
        auto& c = f.c;
        for (Word i = 4; i < 16; i += 4) c.put32(base + i, f.keep(reg, c.u32(from + i)));
        stamp(f, birth(), from + 16, reg);
        stamp(f, checked(), from + 24, reg);
        c.put8(flags(), f.keep(reg, c.u8(from + 32)));
        for (Word i : {36, 40}) c.put32(base + i, f.keep(reg, c.u32(from + i)));
        for (Word i = 44; i < size; ++i) c.put8(base + i, f.keep(reg, c.u8(from + i)));
    }
};

inline void contains(State& s, Port* port) {
    Setup f(s, 0x102ed1f0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.load(31, -0x5078);
    f.spill(30);
    f.load(30, -0x7ba8);
    f.spill(29);
    const Word person = f.keep(29, c.r(4));
    f.spill(28);
    const Assignment a{f.keep(28, c.r(3))};
    f.push(0xa0);
    const Result key{c.sp() + 0x60};
    f.invoke<0x10715880>(0x102ed224, {key.birth()});
    f.invoke<0x10715880>(0x102ed22c, {key.checked()});
    const auto done = [&](Word value) { f.restore<28>(0xa0, value); };
    if (!f.present(person)) {
        f.alert(0x339, 0x102ed24c);
        f.reject(f.load(4, -0x7bac));
        return done(0);
    }
    const Word count = f.keep(0, c.u32(a.count()));
    c.compare(0, Int(count), 0);
    if (!count) return done(0);
    f.invoke<0x1030d6e0>(0x102ed2a8, {person, key.base});
    c.set(4, c.u32(a.results()));
    c.set(3, key.base);
    c.set(5, c.u32(a.count()));
    c.set(6, Result::size);
    f.load(7, -0x5080);
    const Result match{f.invoke<0x10775600>(0x102ed2c0)};
    if (!f.present(match.base)) return done(0);
    const Word hidden = f.keep(0, c.u8(match.flags()) & 1);
    f.record(hidden);
    done(!hidden);
}

struct Results : Setup {
    using Setup::Setup;
    void shrink(Assignment a) {
        const Word n = keep(3, c.u32(a.count()));
        c.put32(a.count(), keep(0, n - 1));
    }
    void order(Assignment a, Word n, Word sort, Word release, bool cached = false) {
        c.compare(0, Int(n), 0);
        c.set(3, c.u32(a.results()));
        if (n) {
            if (cached) c.set(6, c.r(31));
            c.set(5, Result::size);
            if (!cached) load(6, -0x5080);
            invoke<0x10768300>(sort);
        } else {
            invoke<0x10775170>(release);
            c.put32(a.results(), keep(0, 0));
            c.put32(a.capacity(), 0);
        }
    }
};

inline void removeMarked(State& s, Port* port) {
    Results f(s, 0x102ef850, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Assignment a{f.keep(31, c.r(3))};
    f.push(0x40);
    const Word count = f.keep(0, c.u32(a.count()));
    c.compare(0, Int(count), 0);
    if (count) {
        Word index = f.keep(5, 0);
        for (;;) {
            const Word n = f.keep(4, c.u32(a.count()));
            c.compare(0, Int(index), Int(n));
            if (Int(index) >= Int(n)) {
                f.order(a, n, 0x102ef95c, 0x102ef968);
                break;
            }
            const Word offset = f.keep(0, index * Result::size);
            const Word base = f.keep(6, c.u32(a.results()));
            const Result row{f.keep(3, base + offset)};
            const Word marked = f.keep(0, c.u8(row.flags()) & 2);
            f.record(marked);
            if (marked) {
                c.set(5, index - 1);
                const Word last = f.keep(0, (n - 1) * Result::size);
                row.replace(f, f.keep(4, base + last));
                f.shrink(a);
            } else ++index;
            c.set(5, index);
        }
    }
    f.restore<31>(0x40, 1);
}

inline void removeResult(State& s, Port* port) {
    Results f(s, 0x102ef990, port);
    auto& c = f.c;
    f.save<26>();
    const Word compare = f.load(31, -0x5080);
    const Assignment a{f.keep(30, c.r(3))};
    const Word running = f.load(27, -0x7bac);
    const Word person = f.keep(26, c.r(4));
    f.load(28, -0x7ba8);
    f.load(29, -0x5078);
    f.push(0x100);
    const Result key{c.sp() + 0xb0};
    f.invoke<0x10715880>(0x102ef9c0, {key.birth()});
    f.invoke<0x10715880>(0x102ef9c8, {key.checked()});
    const auto fail = [&](Word line, Word back, Word name, Word suffix) {
        f.alert(line, back, name, suffix, 29, 28);
        f.reject(running);
        f.finish<26>(0x100, 0);
    };
    if (!f.present(person)) return fail(0x72e, 0x102ef9e8, 0x90, 0x48);
    f.invoke<0x1030d6e0>(0x102efa34, {person, key.base});
    const Word count = f.keep(5, c.u32(a.count()));
    c.compare(0, Int(count), 0);
    if (!count) return fail(0x738, 0x102efa58, 0x70, 0x40);
    const Word rows = f.keep(4, c.u32(a.results()));
    const Result row{f.invoke<0x10775600>(0x102efaac, {key.base, rows, count, Result::size, compare})};
    if (!f.present(row.base)) return fail(0x742, 0x102efacc, 0x50, 0x38);
    const Word n = f.keep(4, c.u32(a.count()));
    const Word base = f.keep(5, c.u32(a.results()));
    const Word tail = f.keep(0, (n - 1) * Result::size);
    row.replace(f, f.keep(4, base + tail));
    f.shrink(a);
    f.order(a, f.keep(4, c.u32(a.count())), 0x102efbd0, 0x102efbdc, true);
    c.set({{0, 0}, {3, 1}});
    c.put8(a.base + 0x2ac, 0);
    f.finish<26>(0x100, 1);
}
} // namespace cm::aot::player_search

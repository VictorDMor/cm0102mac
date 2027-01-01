#pragma once
#include "search.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::player_search {
// Up to fifty staff records, each with a circular history of ten
// observations. Clearing the header leaves old observations intact.
struct History {
    Word base;
    static constexpr Word size = 452, stride = 44, capacity = 10;
    Word first() const { return base + 448; }
    Word length() const { return base + 449; }
    Word item(Word index) const { return base + 8 + index * stride; }
    void reset(Search& f) const {
        f.c.put16(base + 4, f.keep(0, 0));
        f.c.put8(first(), 0);
        f.c.put8(length(), 0);
    }
};

inline void clearHistory(State& s, Port* port) {
    Search f(s, 0x102feaf0, port);
    auto& c = f.c;
    const History history{c.r(4)};
    const Word person = c.r(5);
    c.put32(history.base, f.keep(0, f.present(person) ? c.u32(person) : Word(-1)));
    history.reset(f);
    c.finish();
}

inline void pruneHistory(State& s, Port* port) {
    Search f(s, 0x102feb20, port);
    auto& c = f.c;
    const Word book = c.r(3);
    const Word staff = f.load(6, -0x7be0);
    c.set(9, 0);
    const Word limit = f.load(5, -0x7be4);
    c.set(7, 0);
    const auto expired = [&](History history) {
        const Word id = f.keep(0, c.u32(history.base));
        c.compare(0, Int(id), -1);
        if (id == Word(-1)) return false;
        const Word offset = f.keep(0, id * 112);
        const Word table = f.keep(4, c.u32(staff));
        const Word person = f.keep(10, table + offset);
        f.record(person);
        if (person) {
            const Int index = f.keep(4, c.u32(person));
            const Int count = f.keep(0, c.u32(limit));
            c.compare(0, index, count);
            if (index >= count) return false;
        }
        // The original still reads the club field for a zero address.
        const Word club = f.keep(4, c.u32(person + 36));
        if (!f.present(club)) return true;
        const Word current = f.keep(4, c.u32(club));
        const Word expected = f.keep(0, c.u32(book));
        c.compare(0, Int(current), Int(expected));
        return current != expected;
    };
    for (Word i = 0; ; ++i) {
        c.compare(0, f.keep(0, i), 50);
        if (i == 50) break;
        const History row{f.keep(8, book + i * History::size) + 4};
        if (expired(row)) {
            c.set({{4, Word(-1)}, {0, 0}});
            c.put32(row.base, -1);
            row.reset(f);
        }
        c.set({{7, (i + 1) * History::size}, {9, i + 1}});
    }
    c.finish();
}

inline void observation(State& s, Port* port) {
    Search f(s, 0x102febc0, port);
    auto& c = f.c;
    const History history{f.keep(5, c.r(3))};
    const Int index = std::int8_t(c.r(4));
    c.set(3, index);
    const Int count = f.keep(0, c.i8(history.length()));
    c.compare(0, index, count);
    if (index >= count) return f.result(0);
    // The index is signed and there is no lower-bound check.
    const Int at = index + Int(f.keep(0, c.i8(history.first())));
    c.compare(0, at, History::capacity);
    f.result(history.item(at >= Int(History::capacity) ? at - History::capacity : Word(at)));
}

inline void average(Search& f, Int sum, Int count) {
    auto& c = f.c;
    if (!f.flag(count)) {
        c.set_f(1, c.f64(f.load(3, -0x507c) + 144));
        return;
    }
    // Both conversions go through the caller's stack and the shared
    // 2^52 + 2^31 constant. A write may change a later read.
    constexpr Word high = 0x43300000;
    const Word numerator = Word(std::int16_t(sum)) ^ 0x80000000;
    const Word denominator = Word(count) ^ 0x80000000;
    c.set({{3, high}, {4, numerator}, {0, denominator}});
    const Word constants = f.load(5, -0x507c);
    c.put32(c.sp() - 4, numerator);
    c.set_f(2, c.f64(constants + 8));
    c.put32(c.sp() - 8, high);
    c.set_f(0, c.f64(c.sp() - 8));
    c.put32(c.sp() - 12, denominator);
    guest::Fpu fp(c);
    c.set_f(1, fp.fsub(c.f(0), c.f(2)));
    c.put32(c.sp() - 16, high);
    c.set_f(0, c.f64(c.sp() - 16));
    c.set_f(0, fp.fsub(c.f(0), c.f(2)));
    c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
}

template<Word field> void aggregate(State& s, Port* port) {
    static_assert(field == 26 || field == 27 || field == 28 || field == 31);
    constexpr bool mean = field == 31;
    constexpr Word entry = mean ? 0x102fed30 : 0x102fec10 + (field - 26) * 96;
    constexpr unsigned cursor = mean ? 6 : 5;
    Search f(s, entry, port);
    auto& c = f.c;
    const History history{c.r(3)};
    Word next = f.keep(cursor, c.u8(history.first()));
    Int sum = 0;
    c.set({{cursor + 1, 0}, {cursor + 2, 0}});
    for (Int i = 0; ; ++i) {
        const Word length = c.u8(history.length());
        const Int count = std::int8_t(length);
        if constexpr (mean) c.set({{4, length}, {0, Word(i)}, {5, Word(count)}});
        else c.set({{4, Word(i)}, {0, Word(count)}});
        c.compare(0, i, count);
        if (i >= count) {
            if constexpr (mean) average(f, sum, count);
            else c.set(3, sum);
            return c.finish();
        }
        const Word offset = Word(std::int8_t(next)) * History::stride + field;
        const Int advanced = std::int8_t(++next);
        c.set({{cursor, next}, {0, Word(advanced)}, {4, offset}});
        c.compare(0, advanced, History::capacity);
        const Word value = c.u8(history.base + offset);
        const Int delta = mean ? Int(value) : std::int8_t(value);
        sum += delta;
        c.set({{0, Word(delta)}, {cursor + 1, Word(sum)}});
        if (advanced == Int(History::capacity)) next = f.keep(cursor, 0);
        c.set(cursor + 2, i + 1);
    }
}
} // namespace cm::aot::player_search

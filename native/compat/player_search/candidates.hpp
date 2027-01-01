#pragma once
#include "search.hpp"

namespace cm::aot::player_search {
// Null items sort last. This includes a pair of nulls, for which the
// comparator returns +1. Preserve the wrapping difference of the keys.
enum class Key : Word { id = 12, firstScore = 36, secondScore = 40, pair = 0 };

template<Key key> void compareItems(State& s, Port* port) {
    constexpr Word entry = key == Key::id ? 0x102fdc90 : key == Key::firstScore ? 0x102fdcc0 :
                           key == Key::secondScore ? 0x102fdcf0 : 0x102ffcb0;
    Search f(s, entry, port);
    auto& c = f.c;
    const Word left = c.r(3), right = c.r(4);
    if (!f.present(left)) return f.result(1);
    if (!f.present(right)) return f.result(-1);
    if constexpr (key == Key::id) {
        const Word b = f.keep(4, c.u32(right + Word(key)));
        f.result(f.keep(0, c.u32(left + Word(key))) - b);
    } else {
        if constexpr (key == Key::pair) {
            const Word b = f.keep(5, c.u32(right));
            const Word a = f.keep(0, c.u32(left));
            c.compare(0, Int(b), Int(a));
            if (a != b) return f.result(b - a);
        }
        constexpr Word offset = key == Key::pair ? 4 : Word(key);
        const Word a = f.keep(3, c.u32(left + offset));
        f.result(f.keep(0, c.u32(right + offset)) - a);
    }
}

struct Candidate {
    Word base;
    static constexpr Word stride = 28;
    Word staff() const { return base + 4; }
    Word flags() const { return base + 20; }
    void copyTo(Search& f, Word dest, Word advanced, Word total) const {
        auto& c = f.c;
        const Word first = f.keep(0, c.u32(base));
        c.set({{3, dest}, {8, advanced}, {10, total}});
        c.put32(dest, first);
        // The last two bytes are padding. The source can overlap the
        // destination, so read and publish one field at a time.
        for (Word offset = 4; offset < 24; offset += 4)
            c.put32(dest + offset, f.keep(0, c.u32(base + offset)));
        c.put16(dest + 24, f.keep(0, c.i16(base + 24)));
    }
};

template<Word required> void selectCandidates(State& s, Port* port) {
    static_assert(required == 0x400 || required == 0x100 || required == 0x200);
    constexpr Word entry = required == 0x400 ? 0x103012d0 : required == 0x100 ? 0x103013a0 : 0x10301470;
    Search f(s, entry, port);
    auto& c = f.c;
    const Int count = std::int8_t(c.r(3));
    c.set(0, count);
    f.record(count);
    const Word maxStaff = f.load(7, -0x7be4);
    const Word items = c.r(4), output = c.r(6);
    c.set(10, 0);
    // The fifth register gates selection, even though the sixth is
    // the output pointer. Equality with the staff bound is accepted.
    if (!count || !f.present(items) || !f.present(c.r(5))) return f.result(0);
    c.set({{0, Word(count)}, {5, 0}, {8, 0}});
    f.record(count);
    f.count(count);
    Word used = 0;
    const auto accepts = [&](Candidate row) {
        const Int id = f.keep(3, c.u32(row.staff()));
        c.compare(0, id, 0);
        if (id < 0) return false;
        const Int high = f.keep(0, c.u32(maxStaff));
        c.compare(0, id, high);
        if (id > high) return false;
        const Word flags = f.keep(3, c.u32(row.flags()));
        f.record(f.keep(0, flags & 0x40000));
        if (flags & 0x40000) return false;
        f.record(f.keep(0, flags & required));
        return bool(flags & required);
    };
    for (Int i = 0; i < count; ++i) {
        const Candidate row{f.keep(9, items + Word(i) * Candidate::stride)};
        if (accepts(row)) {
            const Word dest = output + used * Candidate::stride;
            ++used;
            row.copyTo(f, dest, used * Candidate::stride, used);
        }
        c.set(5, Word(i + 1) * Candidate::stride);
        f.count(count - i - 1);
    }
    f.result(used);
}
} // namespace cm::aot::player_search

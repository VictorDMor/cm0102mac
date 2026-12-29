#pragma once
#include "compat/langlib/phrase.hpp"

namespace cm::aot::langlib {
inline bool Phrase::frenchPrefix() {
    if (caseMarker(0x10729b80, 0x10729bbc)) return true;
    if (before(0x43b, 0x10729c20)) article(-0x3ee4, 'a', 20, 0x10729c50, 0x447, 0x44a);
    else if (before(0x44e, 0x10729c7c)) article(-0x3ee8, 'a', 20, 0x10729cac, 0x45a, 0x45d);
    else if (before(0x461, 0x10729cd8)) {
        convert(name(), c.r(26));
        article(-0x3eec, 'a', 20, 0x10729d2c, 0x46a, 0x46d);
    } else if (before(0x471, 0x10729d58) || before(0x474, 0x10729d6c)) {
        constexpr Word columns[] = {0x2a1, 0x45d, 0x477, 0x47b, 0x45a, 0x480};
        const Word index = grammar::Inflection{{0, 2, 1, 3, 4, 4}, 5}(gender());
        copy(prefix(), pool(columns[index]), 0x10729db4 + index * 16);
    } else if (before(0x482, 0x10729e14)) {
        constexpr Word columns[] = {0x2a1, 0x485, 0x44a, 0x489, 0x447, 0x480};
        const Word index = grammar::frenchArticle(gender());
        copy(prefix(), pool(columns[index]), 0x10729e5c + index * 16);
    } else {
        const Word original = c.r(21);
        auto starts = [&](Word key, Word back) { return find(original, key, back) == original; };
        if (before(0x48e, 0x10729ebc)) {
            if (starts(0x497, 0x10729ed0) || starts(0x49e, 0x10729ee4))
                copy(prefix(), pool(0x4a5), 0x10729ef8);
            else copy(prefix(), pool(0x4ac), 0x10729f08);
        } else if (before(0x4b6, 0x10729f18) || before(0x4bb, 0x10729f2c)) {
            if (starts(0x4c5, 0x10729f40) || starts(0x4cb, 0x10729f54) || starts(0x4d3, 0x10729f68))
                copy(prefix(), pool(0x4d8), 0x10729f7c);
            else if (starts(0x47b, 0x10729f8c)) format(output(), 0x4dc, 0x10729fa4, {original + 4});
            else if (starts(0x489, 0x10729fb4)) format(output(), 0x4e3, 0x10729fcc, {original + 4});
            else if (starts(0x45d, 0x10729fdc)) format(output(), 0x4ea, 0x10729ff4, {original + 3});
            else if (starts(0x44a, 0x1072a004)) format(output(), 0x4f0, 0x1072a01c, {original + 3});
            else copy(prefix(), pool(0x4f6), 0x1072a02c);
        } else return apply(Forms::frenchPrefix, true);
    }
    return true;
}

inline void Phrase::contract() {
    c.set(17, 3);
    for (Literal pattern : {Literal{0x37ce, 0x10738778}, {0x37d5, 0x1073878c},
                            {0x37dc, 0x107387a4}, {0x37e2, 0x107387cc}}) {
        c.set(29, find(output(), pattern.offset, pattern.back));
        if (!c.r(29)) continue;
        if (pattern.offset >= 0x37dc) {
            c.set(17, 2);
            c.put8(c.r(29), 'a');
        }
        break;
    }
    const Word at = c.r(29);
    c.compare_logical(0, at, 0);
    if (!at) return;
    c.put8(at + 1, 'u');
    c.set(31, 2);
    do {
        c.put8(at + c.r(31), c.u8(at + c.r(31) + c.r(17)));
        c.set(31, c.r(31) + 1);
    } while (c.u8(at + c.r(31) + c.r(17)));
    record(0);
    c.put8(at + c.r(31), 0);
}
} // namespace cm::aot::langlib

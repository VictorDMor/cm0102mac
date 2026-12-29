#pragma once
#include "compat/langlib/phrase.hpp"

namespace cm::aot::langlib {
inline void Phrase::select(const Form& row, Forms group, bool isPrefix) {
    using namespace grammar;
    const Word key = row.marker.offset;
    const int code = isPrefix ? gender() : ending();
    const Word dest = isPrefix ? prefix() : suffix();
    auto write = [&](unsigned column) {
        const auto& spelling = row.choices[column];
        copy(dest, pool(spelling.offset), spelling.back);
    };
    auto choose = [&](Inflection columns) { write(columns(code)); };
    if (row.table && row.count == 10) {
        // Italian articles have a fallback column. German replacements
        // go straight to the output and leave it alone for unknown codes.
        const bool whole = group == Forms::germanSuffix;
        const Word limit = whole ? 9 : 8;
        c.compare_logical(0, Word(code), limit);
        if (Word(code) > limit) {
            if (!whole) write(9);
            return;
        }
        const Word target = jump(row.table, code);
        for (const auto& spelling : row.choices) {
            if (target + 12 != spelling.back) continue;
            return copy(whole ? output() : dest, pool(spelling.offset), spelling.back);
        }
        redirect(target);
    }
    switch (group) {
    case Forms::frenchPrefix:
        switch (key) {
        case 0x4f9:
        case 0x56a:
        case 0x5a0: {
            // The latter two use the suffix code and copy again after
            // the initial-letter check. Both writes are observable.
            const bool repeat = key != 0x4f9;
            const int form = repeat ? ending() : gender();
            if (!form) {
                const bool first = letter(c.r(21), 'A', 56, row.table,
                    row.choices[0].back - 12, row.choices[1].back - 12);
                write(first ? 0 : 1);
                if (repeat) write(2);
                return;
            }
            const Inflection columns = repeat ? Inflection{{0, 2, 3, 5, 4, 4}, 6}
                                               : Inflection{{0, 2, 3, 4, 5, 5}, 6};
            return write(columns(form));
        }
        case 0x3dd:
            if (code == 2) write(1);
            return choose({{0, 0, 2, 2, 0, 0}, 3});
        case 0x540:
            if (code == 2) write(2);
            return choose({{0, 1, 3, 3, 1, 1}, 4});
        case 0x554: return choose({{0, 2, 1, 3, 4, 4}, 5});
        case 0x55a: return choose({{0, 0, 1, 2, 3, 3}, 4});
        default: return choose(frenchArticle);
        }
    case Forms::frenchSuffix:
        if (key == 0x5d6 || key == 0x831) return choose({{0, 1, 0, 2, 1, 0}, 3});
        if (key == 0x64f) return choose({{0, 1, 0, 2, 0, 0}, 3});
        return choose(frenchEnding);
    case Forms::italianSuffix:
        if (key == 0xdbe) return write(code <= 1 ? 1 : 0);
        return choose({{0, 1, 2, 2, 2, 2}, 2});
    case Forms::germanPrefix:
        if (key == 0x11fb || key == 0x120e || key == 0x1241) return choose(germanOblique);
        if (key == 0x132a || key == 0x132e) return choose({{0, 1, 2, 1, 3, 4}, 4});
        if (key == 0x133b || key == 0x1347) return choose({{0, 1, 2, 0, 3, 4}, 4});
        if (key == 0x1353) return choose({{0, 1, 2, 1, 0, 3}, 3});
        if (key == 0x1366) return choose({{0, 1, 2, 0, 0, 3}, 3});
        choose(row.count == 3 ? germanCommon : germanArticle);
        if (key == 0x1137 && code == 4) capitalize();
        return;
    case Forms::germanSuffix:
        if (key == 0x383) return choose({{0, 0, 1, 0, 1, 2}, 2});
        if (row.marker.back >= 0x10730368 && row.marker.back < 0x10730aa8) return choose(germanEnding);
        if (row.marker.back >= 0x10730aa8 && row.marker.back < 0x10731d3c) return choose(germanOblique);
        if (key == 0x23fa) return choose({{0, 2, 1, 0, 1, 3}, 3});
        [[fallthrough]];
    case Forms::germanEnding:
        return choose(row.count == 3 ? germanCommon : germanArticle);
    case Forms::portuguesePrefix:
        if (key == 0x260a && code == 100) return c.put8(dest, 0);
        [[fallthrough]];
    case Forms::portugueseSuffix:
        return choose(portugueseArticle);
    case Forms::spanishPrefix:
        if (key == 0x2939) {
            if (code == 100) return write(5);
            return choose({{0, 1, 2, 3, 4, 0}, 6});
        }
        if (row.count == 6) return choose(spanishArticle);
        [[fallthrough]];
    case Forms::spanishSuffix:
    case Forms::spanishEnding:
        if (row.count == 3) return choose(spanishEnding);
        if (isPrefix || key == 0x3282 || key == 0x36b2) return choose({{0, 0, 1, 2, 3, 0}, 4});
        return choose({{0, 0, 1, 2, 3, 1}, 4});
    default: throw std::logic_error("Unknown language form");
    }
}

inline bool Phrase::apply(Forms group, bool isPrefix) {
    const Word marker = c.r(isPrefix ? 28 : 24);
    for (const auto& row : forms[unsigned(group)]) {
        if (!equal(marker, pool(row.marker.offset), row.marker.back) &&
            !(row.alias.back && equal(marker, pool(row.alias.offset), row.alias.back))) continue;
        if (group == Forms::germanSuffix && row.marker.offset == 0x383 && ending() == 100) {
            if (!hasName()) {
                emptyPossessive = true;
                return false;
            }
            if (endsInS()) format(suffix(), 0x2a1, 0x10730338);
            else format(suffix(), 0x383, 0x10730348);
        } else select(row, group, isPrefix);
        return true;
    }
    return false;
}
} // namespace cm::aot::langlib

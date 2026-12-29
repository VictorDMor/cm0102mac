#pragma once
#include "compat/langlib/phrase.hpp"

namespace cm::aot::langlib {
// Swedish, Norwegian and Danish share the same search, with distinct
// exception lists, guest return addresses and final-letter tables.
inline bool Phrase::nordicPossessive(Word table, Word base, int slot, bool danish) {
    auto item = [&] { return c.u32(table + 4 * c.r(31)); };
    auto difference = [&](Word back) {
        c.set(17, length(name(), back));
        return c.r(17) - length(item(), back + 16);
    };
    c.set(31, 0);
    while (!equal(item(), pool(0x342), base + 0x84) && !c.r(29)) {
        // Keep unsigned wraparound even for a longer exception than the
        // name. The comparison starts relative to the caller's source.
        if (difference(base) != 0) {
            const Word offset = difference(base + 0x20);
            if (equal(c.r(21) + offset, item(), base + 0x44))
                c.set(29, name() + difference(base + 0x54));
        }
        c.set(31, c.r(31) + 1);
    }
    const Word split = c.r(29);
    if (split) {
        c.set(31, 0);
        while (!equal(name() + c.r(31), split, base + 0xcc) && c.u8(name() + c.r(31))) {
            c.put8(stem() + c.r(31), c.u8(name() + c.r(31)));
            c.set(31, c.r(31) + 1);
        }
        c.compare(0, int(c.r(31)), 0);
        if (!c.r(31)) return false;
    } else if (!hasName()) return false;
    directResult = true;
    const bool wide = danish && !split;
    const Word plain = base + (split ? 0x124 : 0x1b8);
    if (letter(name() + c.r(31) - 1, wide ? 'C' : 'S', wide ? 55 : 39,
               split ? slot : slot - 4, plain, plain + 24))
        format(output(), 0x164, plain + 16, {name()});
    else if (split) format(output(), 0x3e2, plain + 48, {stem(), c.r(24), split});
    else format(output(), 0x3e9, plain + 44, {name(), c.r(24)});
    return true;
}

inline bool Phrase::nordic(Word lang) {
    if (lang == 10) {
        constexpr Word keys[] = {0x3b9, 0x3c5, 0x3d1, 0x3d7};
        if (caseMarker(0x10728db4, 0x10728df0, true) || decline(0x10738960, 0x10728e90, keys))
            return true;
        if (after(0x3dd, 0x10728f68)) copy(suffix(), pool(0x3dd), 0x10728f7c);
        else if (after(0x3e0, 0x10728f8c)) copy(suffix(), pool(0x3e0), 0x10728fa0);
        else if (possessive(0x10728fb0)) return nordicPossessive(c.r(22), 0x10728fe0, -0x3ecc, false);
    } else if (lang == 8) {
        if (caseMarker(0x107291e4, 0x10729220, true)) return true;
        struct Article { Word key, back, spelling; bool lowercase; };
        constexpr Article articles[] = {
            {0x3ee, 0x107292c0, 0x3f1, false}, {0x3dd, 0x107292fc, 0x3f9, false},
            {0x401, 0x10729338, 0x3f1, true}, {0x40a, 0x107293c0, 0x3f9, true}};
        for (const auto& row : articles) {
            if (!before(row.key, row.back)) continue;
            copy(prefix(), pool(row.spelling + (gender() ? 4 : 0)), row.back + (gender() ? 44 : 28));
            if (row.lowercase) lower();
            return true;
        }
        constexpr Word keys[] = {0x3b9, 0x3c5, 0x413, 0x3d1, 0x3d7, 0x41f};
        if (decline(0x10738870, 0x10729448, keys)) return true;
        if (after(0x425, 0x1072958c)) {
            if (length(name(), 0x1072959c) > 4 &&
                (equal(name() - 4 + length(name(), 0x107295b0), pool(0x429), 0x107295c0)
                 || equal(name() - 4 + length(name(), 0x107295d0), pool(0x42e), 0x107295e0))) {
                format(stem(), 0x433, 0x107295fc, {name()});
                copy(name(), stem(), 0x10729608);
            }
        } else if (possessive(0x10729618)) return nordicPossessive(c.r(20), 0x10729648, -0x3ed4, false);
    } else {
        if (caseMarker(0x1072984c, 0x10729888, true)) return true;
        if (after(0x439, 0x10729928)) copy(suffix(), pool(0x439), 0x1072993c);
        else if (possessive(0x1072994c)) return nordicPossessive(c.r(23), 0x1072997c, -0x3edc, true);
    }
    return true;
}
} // namespace cm::aot::langlib

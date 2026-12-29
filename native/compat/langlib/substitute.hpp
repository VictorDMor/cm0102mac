#pragma once
#include "compat/langlib/dictionaries.hpp"
#include "compat/langlib/french.hpp"
#include "compat/langlib/nordic.hpp"

namespace cm::aot::langlib {
inline bool Phrase::britishOrDutch(bool dutch) {
    if (!dutch && before(0x37d, 0x10728b70)) capitalize();
    if (possessive(dutch ? 0x10728d08 : 0x10728ba8)) {
        if (!hasName()) return false;
        if (dutch) {
            if (endsInS()) format(suffix(), 0x2a1, 0x10728d88);
            else format(suffix(), 0x383, 0x10728d98);
        } else if (endsInS()) format(suffix(), 0x387, 0x10728c24);
        else format(suffix(), 0x389, 0x10728c34);
    }
    if (!dutch) {
        if (before(0x38c, 0x10728c40)) article(-0x3ec4, 'A', 52, 0x10728c70, 0x38f, 0x393);
        else if (before(0x396, 0x10728c9c)) article(-0x3ec8, 'A', 52, 0x10728cd0, 0x399, 0x39d);
    }
    return true;
}

inline bool Phrase::localized(Word lang) {
    auto suffixPass = [&](Word check, Word empty, Forms group, Word unknown) {
        if (after(0x383, check)) copy(suffix(), pool(0x2a1), empty);
        else if (!apply(group, false)) clearUnknown(c.r(24), unknown);
    };
    auto secondPass = [&](bool matched, Forms group, Word unknown) {
        if (!matched) c.set(17, 0);
        if (!apply(group, false) && !matched) clearUnknown(c.r(24), unknown);
    };
    switch (lang) {
    case 0: case 7: return britishOrDutch(lang == 7);
    case 6: case 8: case 10: return nordic(lang);
    case 2:
        if (!frenchPrefix()) clearUnknown(c.r(28), 0x1072a6b8);
        suffixPass(0x1072a6c4, 0x1072a6d8, Forms::frenchSuffix, 0x1072b460);
        break;
    case 4:
        if (!caseMarker(0x1072b47c, 0x1072b4b8) && !apply(Forms::italianPrefix, true))
            clearUnknown(c.r(28), 0x1072be6c);
        suffixPass(0x1072be78, 0x1072be8c, Forms::italianSuffix, 0x1072cc8c);
        break;
    case 3: {
        constexpr Word keys[] = {0xf35, 0xf40, 0xf4b, 0xf56, 0xf5b, 0xf60};
        if (before(0x37d, 0x1072ccac) || before(0xf2f, 0x1072ccc0)) capitalize();
        else if (before(0x3a0, 0x1072ccfc)) lower();
        else if (!decline(0x10738a30, 0x1072cd60, keys) && !apply(Forms::germanPrefix, true))
            clearUnknown(c.r(28), 0x1072f958);
        const bool matched = apply(Forms::germanSuffix, false);
        if (emptyPossessive) return false;
        secondPass(matched, Forms::germanEnding, 0x10733bc4);
        break;
    }
    case 9:
        if (!caseMarker(0x10733be0, 0x10733c1c) && !apply(Forms::portuguesePrefix, true))
            clearUnknown(c.r(28), 0x10734490);
        suffixPass(0x1073449c, 0x107344b0, Forms::portugueseSuffix, 0x107349ec);
        break;
    case 5: {
        if (!caseMarker(0x10734a08, 0x10734a44) && !apply(Forms::spanishPrefix, true))
            clearUnknown(c.r(28), 0x10734f9c);
        const bool shortForm = after(0x383, 0x10734fa8);
        if (shortForm) copy(suffix(), pool(0x2a1), 0x10734fbc);
        secondPass(shortForm || apply(Forms::spanishSuffix, false), Forms::spanishEnding, 0x10738710);
        break;
    }
    }
    return true;
}

inline Word Phrase::compose() {
    const Word lang = language();
    if (!localized(lang)) return 0;
    if (directResult) return output();
    if (c.u8(output())) {
        // Scandinavian possessives finish directly. Other replacements
        // must still receive the prefix and suffix.
        format(c.sp() + 0x38, 0x3e2, 0x10738734, {prefix(), output(), suffix()});
        copy(output(), c.sp() + 0x38, 0x10738740);
    } else format(output(), 0x3e2, 0x1073875c, {prefix(), name(), suffix()});
    c.compare(0, int(language()), 2);
    if (language() == 2) contract();
    return output();
}

inline void substitute(State& s, Port* port) {
    Phrase p(s, port);
    auto& c = p.c;
    p.save<17>();
    c.set({{18, c.toc(-0x3eb4)}, {21, c.r(3)}, {23, c.toc(-0x3ec0)}, {28, c.r(4)},
           {20, c.toc(-0x3ebc)}, {24, c.r(5)}, {22, c.toc(-0x3eb8)}, {27, c.r(6)},
           {26, c.toc(-0x618c)}, {25, c.r(7)}, {19, c.toc(-0x62bc)}, {29, 0},
           {30, c.toc(-0x3e98)}, {17, 1}, {31, 0}});
    p.push(0xb40);
    c.put8(p.suffix(), 0);
    c.put8(p.output(), 0);
    c.put8(p.prefix(), 0);
    // This entire temporary survives in reused stack storage.
    for (; c.r(31) < 550; c.set(31, c.r(31) + 1)) c.put8(p.stem() + c.r(31), 0);
    p.copy(p.name(), c.r(21), 0x10728b48);
    c.compare_logical(0, c.r(21), 0);
    try {
        p.finish<17>(0xb40, c.r(21) ? p.compose() : p.pool(0x2a1));
    } catch (const Phrase::Resumed&) {
        // The continuation restored the caller.
    }
}
} // namespace cm::aot::langlib

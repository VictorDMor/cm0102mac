#pragma once
#include "auto_leagues.hpp"
#include "localization_catalog_adapter.hpp"

namespace cm::aot::setup_start {
struct AutoOptions : AutoLeagues {
    using AutoLeagues::AutoLeagues;
    Word languages{};
    Word holiday() const { return at(0x850); }

    // Removing a space shifts the suffix left by one, but the scan still
    // advances. Adjacent spaces can therefore leave a space behind.
    void compact() {
        trim(line(), 0x103420ac);
        keep(15, 0);
        for (;;) {
            const auto cursor = keep(3, line() + c.r(15));
            const auto ch = keep(4, c.u8(cursor));
            if (!flag(ch)) break;
            c.compare(0, std::int8_t(ch), ' ');
            if (ch == ' ') invoke<0x1077dbf0>(0x103420d0, {cursor, cursor + 1});
            keep(15, c.r(15) + 1);
        }
    }

    bool contains(Word text, Word token, Word back) {
        return present(invoke<0x1077dda0>(back, {text, pool + token}));
    }
    void sizeOption(bool stats) {
        const auto value = keep(15, line() + (stats ? 12 : 9));
        if (contains(value, 0x1114, stats ? 0x10342198 : 0x10342110))
            invoke<0x1013f680>(stats ? 0x103421ac : 0x10342124, {config(), stats ? 0x200u : 1u});
        else if (contains(value, stats ? 0x1138 : 0x111b, stats ? 0x103421bc : 0x10342134))
            invoke<0x1013f680>(stats ? 0x103421d0 : 0x10342148, {config(), stats ? 0x400u : 2u});
        else if (contains(value, stats ? 0x113e : 0x1123, stats ? 0x103421e0 : 0x10342158))
            invoke<0x1013f680>(stats ? 0x103421f4 : 0x1034216c, {config(), stats ? 0x800u : 4u});
    }
    void language() {
        for (Word i = 0; i < 11; ++i) {
            c.set({{15, i}, {3, i}});
            owned<try_modern_localization_catalog>(0x10726da0, 0x103426d0);
            if (!flag(c.r(3))) continue;
            if (flag(i) && present(c.u32(nations)) && !flag(database(0x100b8b80, 0x103426f4, i))) continue;
            if (!present(invoke<0x1077dda0>(0x10342710, {line() + 9, c.u32(languages + 4 * i)}))) continue;
            invoke<0x1013fb60>(0x10342724, {config(), i});
            invoke<0x1013feb0>(0x1034272c, {config()});
            return;
        }
        keep(15, 11);
        c.compare(0, 11, 11);
    }
    void toggle(Word length, int slot, Word yes, Word no) {
        const auto text = keep(15, line() + length);
        const bool enabled = contains(text, 0x118b, yes);
        if (enabled || contains(text, 0x118f, no)) c.put8(slot ? load(3, slot) : holiday(), enabled);
    }
    void processLine() {
        compact();
        if (prefix(line(), 0x110a, 9, 0x103420f8)) sizeOption(false);
        else if (prefix(line(), 0x112b, 12, 0x10342180)) sizeOption(true);
        else if (prefix(line(), 0x1144, 19, 0x10342208)) leagues(true);
        else if (prefix(line(), 0x1158, 19, 0x10342494)) leagues(false);
        else if (prefix(line(), 0x116c, 9, 0x103426b4)) language();
        else if (prefix(line(), 0x1176, 20, 0x10342760)) toggle(20, -0x642c, 0x10342778, 0x1034279c);
        else if (prefix(line(), 0x1192, 21, 0x103427c4)) toggle(21, -0x7448, 0x103427dc, 0x10342800);
        else if (prefix(line(), 0x11a8, 11, 0x10342828)) toggle(11, 0, 0x10342840, 0x10342860);
    }
};
} // namespace cm::aot::setup_start

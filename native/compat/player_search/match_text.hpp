#pragma once
#include "report_data.hpp"

namespace cm::aot::player_search {
struct MatchText : ReportData {
    using ReportData::ReportData;
    struct Wording {
        Word start;
        Word named[3], unnamed[3];
    };
    static constexpr Wording wording[] = {
        {0x102f99b4, {0xe37, 0xf0f, 0xfe5}, {0x10c0, 0x1189, 0x1250}},
        {0x102f9e84, {0x131c, 0x13ee, 0x14be}, {0x1593, 0x1656, 0x1717}},
        {0x102fa344, {0x17dd, 0x18c0, 0x19a1}, {0x1a87, 0x1b5b, 0x1c2d}},
        {0x102fa804, {0x1d04, 0x1de1, 0x1ebc}, {0x1f9c, 0x206a, 0x2136}},
        {0x102facc4, {0x2207, 0x22d5, 0x23a1}, {0x2472, 0x2531, 0x25f0}},
        {0x102fb184, {0x26b2, 0x27a4, 0x2894}, {0x2989, 0x2a6c, 0x2b4d}},
        {0x102fb644, {0x2c33, 0x2d04, 0x2dd3}, {0x2ea7, 0x2f69, 0x3029}},
        {0x102fbb0c, {0x30ee, 0x31e2, 0x32d3}, {0x33c9, 0x34ad, 0x358f}},
        {0x102fbfcc, {0x3676, 0x3754, 0x3830}, {0x3911, 0x39e0, 0x3aad}},
        {0x102fc484, {0x3b7f, 0x3c6c, 0x3d56}, {0x3e45, 0x3f22, 0x3ffd}}
    };
    Word score() const { return at(0x338); }
    Word event() const { return at(0x400); }
    Word slot(Word i) const { return at(56 + i * 4); }

    const Wording& assessment() {
        const Word now = c.r(24), potential = c.r(23);
        if (equal(now, 5) || (equal(now, 4) && equal(potential, 5))) return wording[0];
        if (equal(now, 4) || (equal(now, 3) && equal(potential, 5))) return wording[1];
        if (equal(potential, 5)) return wording[2];
        if (equal(potential, 4)) return wording[3];
        if (equal(now, 3)) return wording[4];
        if (equal(now, 2)) return wording[5];
        if (equal(potential, 3)) return wording[6];
        if (!flag(now) && equal(potential, 2)) return wording[7];
        return equal(now, 1) ? wording[8] : wording[9];
    }
    void scoreline() {
        const Word second = keep(7, c.u8(game() + 29));
        const Word first = keep(5, c.u8(game() + 28));
        const Int away = keep(0, std::int8_t(second));
        c.set(6, second);
        const Int home = keep(3, std::int8_t(first));
        c.compare(0, home, away);
        if (home < away) c.set(6, first);
        c.set({{3, Word(home)}, {0, Word(away)}});
        c.compare(0, home, away);
        if (home > away) c.set(7, first);
        invoke<0x1077b720>(0x102f999c, {score(), pool(0xe20), Word(std::int8_t(c.r(7))),
                                      Word(std::int8_t(c.r(6)))});
    }
    bool competition() {
        if (half(keep(4, c.i16(game() + 12)))) return true;
        if (!equal(keep(0, c.i16(game() + 14)), 0)) return true;
        return flag(c.r(19));
    }
    void eventName(Word start) {
        if (flag(c.r(19))) {
            phrase(start + 0x34, {event(), pool(0xe26)});
            c.set(0, 100);
        } else {
            const Word stage = keep(5, c.i16(game() + 14));
            invoke<0x104769d0>(start + 0x54, {0, c.r(4), stage, 1, event(), 200});
            if (equal(invoke<0x1077dc90>(start + 0x60, {event(), pool(0xe2e)}), 0))
                c.put8(event(), keep(0, 102));
            c.set(4, c.i16(game() + 12));
            c.set(3, 0);
            c.set(5, c.i16(game() + 14));
            c.set(0, invoke<0x10476ec0>(start + 0x84, {0, c.r(4), c.r(5), 1}));
        }
    }
    unsigned result(bool named) {
        const Word first = keep(named ? 4 : 3, c.u8(game() + 28));
        const Word second = keep(named ? 3 : 0, c.u8(game() + 29));
        const Int a = keep(named ? 4 : 3, std::int8_t(first));
        const Int b = keep(named ? 3 : 0, std::int8_t(second));
        c.compare(0, a, b);
        return a > b ? 0 : a == b ? 1 : 2;
    }

    // The two forms use a different set of varargs. Publish the stack
    // arguments in order, including the repeated grammar selectors.
    void namedResult(Word label, Word back) {
        const Word awayId = keep(4, c.u32(game() + 24));
        const Word role = keep(5, std::int8_t(c.r(13)));
        const Word homeId = keep(3, c.u32(game() + 20));
        c.set(6, author());
        const Word table = keep(8, c.u32(c.r(27)));
        const Word away = keep(4, awayId * 584);
        c.set({{9, position()}, {7, table + 578}});
        const Word home = keep(11, homeId * 584);
        const Word second = keep(10, c.i8(table + 578 + away));
        c.set(3, away + 494);
        const Word first = keep(7, c.u8(table + 578 + home));
        c.set({{4, home + 494}, {14, table + home + 494}, {11, table + away + 494}});
        c.put32(slot(0), second);
        c.set({{7, Word(std::int8_t(first))}, {16, playerName()}, {13, score()}});
        c.put32(slot(1), author());
        c.set({{12, event()}, {6, role}, {8, c.r(7)}});
        c.put32(slot(2), c.r(25));
        c.set({{3, sentence()}, {4, pool(label)}});
        c.put32(slot(3), position());
        c.set(9, std::int8_t(c.r(0)));
        c.put32(slot(4), playerName());
        c.put32(slot(5), c.r(14));
        c.put32(slot(6), score());
        c.put32(slot(7), event());
        c.put32(slot(8), c.r(11));
        phrase(back, {});
    }
    void unnamedResult(Word label, Word back) {
        const Word awayId = keep(3, c.u32(game() + 24));
        c.set(6, author());
        const Word homeId = keep(0, c.u32(game() + 20));
        c.set(8, position());
        const Word table = keep(10, c.u32(c.r(27)));
        const Word away = keep(3, awayId * 584);
        c.set({{11, score()}, {7, table + 578}});
        const Word home = keep(4, homeId * 584);
        const Word second = keep(9, c.u8(table + 578 + away));
        c.set({{0, away + 494}, {5, Word(std::int8_t(c.r(13)))}});
        const Word first = keep(7, c.u8(table + 578 + home));
        c.set({{3, home + 494}, {12, table + home + 494}, {4, playerName()}});
        c.put32(slot(0), author());
        c.set({{0, table + away + 494}, {9, Word(std::int8_t(second))}, {7, Word(std::int8_t(first))}});
        c.put32(slot(1), c.r(25));
        c.set({{6, c.r(5)}, {10, c.r(9)}, {3, sentence()}});
        c.put32(slot(2), position());
        c.set(8, c.r(7));
        c.put32(slot(3), playerName());
        c.set(4, pool(label));
        c.put32(slot(4), c.r(12));
        c.put32(slot(5), score());
        c.put32(slot(6), c.r(0));
        phrase(back, {});
    }

    void clubLink(Word field, Word back) {
        const Word id = keep(0, c.u32(field));
        c.set(3, output());
        const Word base = keep(4, c.u32(c.r(27)));
        c.set(5, 0x7d5);
        const Word club = base + keep(0, id * 584);
        invoke<0x1074bab0>(back, {output(), club + 494, 0x7d5, club});
    }
    void links(Word start) {
        clubLink(game() + 20, start + 0x454);
        const Word cell = load(3, -0x7b4c);
        const Word day = keep(0, c.i16(game()));
        c.set(3, c.u32(cell));
        c.set(4, c.u32(game() + 32));
        c.set(7, day & 65535);
        c.set(5, c.u32(game() + 20));
        c.set(6, c.u32(game() + 24));
        c.set(8, c.u16(game() + 2));
        if (flag(invoke<0x1029eb20>(start + 0x478))) {
            const Word link = keep(6, c.u32(game() + 32));
            invoke<0x1074bab0>(start + 0x494, {output(), score(), 0x7d3, link});
        }
        clubLink(game() + 24, start + 0x4b4);
    }
    void match() {
        scoreline();
        const Wording& words = assessment();
        const Word start = words.start;
        if (competition()) {
            eventName(start);
            const unsigned outcome = result(true);
            constexpr Word calls[] = {0x12c, 0x1c0, 0x250};
            namedResult(words.named[outcome], start + calls[outcome]);
            invoke<0x1074b830>(start + 0x25c, {output(), sentence()});
            const Word id = keep(0, c.u32(game() + 8));
            c.set(3, output());
            const Word cell = load(4, -0x7bbc);
            c.set(5, 0x7d0);
            const Word offset = keep(0, id * 108);
            const Word table = keep(6, c.u32(cell));
            invoke<0x1074bab0>(start + 0x280, {output(), event(), 0x7d0, table + offset});
        } else {
            const unsigned outcome = result(false);
            constexpr Word calls[] = {0x31c, 0x3a4, 0x428};
            unnamedResult(words.unnamed[outcome], start + calls[outcome]);
            invoke<0x1074b830>(start + 0x434, {output(), sentence()});
        }
        links(start);
    }
};
} // namespace cm::aot::player_search

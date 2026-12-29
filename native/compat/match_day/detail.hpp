#pragma once
#include "day.hpp"

namespace cm::aot::match_day {
// Which results appear on a manager's match day depends on competition
// membership and, for national teams, the region of both nations.
struct Detail : DayCall {
    const Word fixture = c.r(3);
    Word continents, competitions, count, base;
    Detail(State& s, Port* port) : DayCall(s, 0x101cdda0, port) {
        save<25>();
        c.set(26, fixture);
        c.set(3, c.toc(-0x7a50));
        continents = constant(28, -0x7520);
        competitions = constant(29, -0x7b5c);
        count = constant(30, -0x7be4);
        base = constant(31, -0x7be0);
        push(0x60);
    }
    Word manager(Word i) {
        const Word n = c.u32(count), first = bind(4, c.u32(base));
        return first + (n - i - 1) * 0x70;
    }
    bool matches(Word id, Int slot) {
        const auto value = cell(slot);
        return equal(id, value);
    }
    bool selected(Word slot, Word site) {
        record(byte(call(0x100c7d00, site, {c.u32(fixture + slot)})));
        if (c.cr(0) & 2) return false;
        const auto nation = c.u32(c.u32(fixture + slot) + 44);
        record(Word(c.i8(nation + 0x120)));
        return !(c.cr(0) & 2);
    }
    bool followsClub() {
        for (Word i = 0; i < 16; ++i) {
            c.set(28, i);
            const Word human = manager(i);
            if (c.u8(human + 107) != 1) continue;
            if (!bind(4, c.u32(human + 36))) continue;
            const Word competition = c.u32(fixture + 20);
            const Word table = bind(5, c.u32(competitions));
            record(byte(call(0x10451570, 0x101cded0, {c.u32(table + c.u32(competition) * 4)})));
            if (!(c.cr(0) & 2)) return true;
        }
        signedValue(16, 16);
        return false;
    }
    bool domestic() {
        const Word settings = cell(-0x7b34);
        if (settings) {
            record(byte(call(0x104abf40, 0x101cdf54, {settings})));
            if (!(c.cr(0) & 2)) return false;
        }
        const Word first = bind(5, c.u32(base)), n = bind(4, c.u32(count));
        for (Word i = 0; i < 16; ++i) {
            c.set(8, i);
            const Word human = first + (n - i - 1) * 0x70;
            if (c.u8(human + 107) != 1) continue;
            const Word team = bind(6, c.u32(human + 36));
            if (!team) continue;
            const Word competition = bind(7, c.u32(fixture + 20));
            if (c.u32(team + 44) != c.u32(competition + 8)) continue;
            auto member = [&](Word club) {
                return equal(c.u32(club + 48), competition) || equal(c.u32(club + 56), competition);
            };
            return !member(c.u32(fixture + 28)) || member(team);
        }
        c.set(8, 16);
        signedValue(16, 16);
        return false;
    }
    Word region(Word competition) {
        if (Word value = c.u32(competition + 4)) return value;
        const Word id = bind(5, c.u32(competition));
        auto get = [&](Int slot) {
            const Word index = c.toc(slot);
            return bind(5, c.u32(continents)) + c.u32(index) * 200;
        };
        if (matches(id, -0x7ae8) || matches(id, -0x6950)) return get(-0x7974);
        if (matches(id, -0x7ae0)) return get(-0x6b94);
        if (matches(id, -0x7adc)) return get(-0x6b98);
        if (matches(id, -0x7aec) || matches(id, -0x6948) || matches(id, -0x7af0)) return get(-0x7a70);
        if (matches(id, -0x7ad8)) return get(-0x7970);
        if (matches(id, -0x7ae4) || matches(id, -0x694c)) return get(-0x6b9c);
        return 0;
    }
    bool followsNation(Word nation, Word site) {
        const Word team = call(0x100c76c0, site, {nation});
        const Word competition = bind(5, c.u32(fixture + 20)), table = bind(6, c.u32(competitions));
        record(byte(call(0x10451570, site + 28, {c.u32(table + c.u32(competition) * 4), team})));
        return !(c.cr(0) & 2);
    }
    bool international(Word competition) {
        const Word continent = bind(27, region(competition));
        if (!continent && !matches(bind(4, c.u32(competition)), -0x7a40)) return true;
        for (Word i = 0; i < 16; ++i) {
            c.set(28, i);
            const Word human = bind(25, manager(i));
            if (c.u8(human + 107) != 1) continue;
            if (followsNation(c.u32(human + 12), 0x101ce1b0)) return true;
            if (const Word team = c.u32(human + 36)) {
                const Word nation = c.u32(team + 44);
                if (equal(c.u32(nation + 116), continent) ||
                    equal(c.u32(bind(4, c.u32(human + 12)) + 116), continent) || followsNation(nation, 0x101ce220))
                    return true;
            }
        }
        signedValue(16, 16);
        return false;
    }
    bool show() {
        Word competition = bind(4, c.u32(fixture + 20));
        const Word first = c.u32(c.r(3)), id = bind(5, c.u32(competition));
        if (first == id || matches(id, -0x7aa8)) return selected(28, 0x101cddf0) || selected(32, 0x101cde14);
        if (matches(id, -0x6940) || matches(id, -0x6944)) return false;
        if (byte(call(0x10494d20, 0x101cde74, {cell(-0x7b54)}))) return followsClub();
        competition = c.u32(fixture + 20);
        if (matches(bind(4, c.u32(competition)), -0x7a2c)) {
            const Word round = half(call(0x104648c0, 0x101cdf1c, {Word(c.i16(fixture + 48))}));
            if (signedValue(round, 150) != 150) return false;
        }
        competition = bind(4, c.u32(fixture + 20));
        return c.u32(competition + 8) ? domestic() : international(competition);
    }
};
inline void matchDetail(State& s, Port* port) {
    Detail f(s, port);
    f.finish<25>(0x60, f.show());
}
} // namespace cm::aot::match_day

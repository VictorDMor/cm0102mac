#pragma once
#include "viewer.hpp"

namespace cm::aot::match_day {
inline void startNext(State& s, Port* port) {
    Viewer f(s, 0x101cd350, port);
    auto& c = f.c;
    f.save<23>();
    const auto calendar = f.constant(28, -0x7b20);
    const auto queue = f.bind(24, c.r(3));
    f.constant(29, -0x7bac);
    f.constant(30, -0x7ba8);
    f.constant(31, -0x52f0);
    f.push(0xb0);
    const Word cursor = c.u32(queue + 48);
    if (f.signedValue(cursor, -2) == -2) return f.finish<23>(0xb0, 0);
    if (Int(cursor) >= 0 && !f.equal(c.u32(c.u32(queue + 28) + cursor * 108 + 88))) {
        f.problem(0x67e, 0x68, 0x40, 0x101cd3bc);
        return f.finish<23>(0xb0, 0);
    }
    // First scan gives priority to marked fixtures. Restart from the
    // beginning once, then publish the end sentinel for subsequent calls.
    for (;;) {
        for (Word i = c.u32(queue + 48) + 1; Int(i) < Int(c.u32(queue + 36)); ++i) {
            c.set(26, i);
            const auto stride = f.bind(27, i * Queue::stride);
            const auto row = f.bind(25, c.u32(queue + 28) + stride);
            if (c.i8(row + 71) == -2 || (c.u8(queue + 52) == 1 && !c.u8(c.u32(row + 100) + 13))) continue;
            if (byte(f.call(0x1014c2e0, 0x101cd458, {c.u32(row + 32), 0, c.u8(row + 68), 0, 0})) ||
                byte(f.call(0x1014c2e0, 0x101cd478, {c.u32(row + 36), 0, c.u8(row + 69), 0, 0})))
                continue;
            if (c.i8(row + 71) != -1 || c.u32(row + 88) || c.u8(row + 84)) continue;
            f.call(0x10430090, 0x101cd4bc, {c.u32(calendar), row + 4, Word(-3), 0});
            f.allocate(row, 0x101cd4c8, 23);
            if (f.equal(c.u32(row + 88))) {
                f.problem(0x6a3, 0x48, 0x38, 0x101cd4fc);
                continue;
            }
            const Word quick = f.call(0x101ce4d0, 0x101cd540, {row + 4});
            f.call(0x101d1760, 0x101cd558, {c.u32(row + 88), row + 4, quick, 0, 0});
            c.put32(queue + 48, i);
            return f.finish<23>(0xb0, 1);
        }
        if (f.signedValue(c.u8(queue + 52), 1) != 1) break;
        c.put8(queue + 52, 2);
        c.put32(queue + 48, Word(-1));
    }
    c.put32(queue + 48, Word(-2));
    f.finish<23>(0xb0, 0);
}

struct Simulation : DayCall {
    const Word game = c.r(3);
    Word regions, nations, options;
    Simulation(State& s, Port* port) : DayCall(s, 0x101ce4d0, port) {
        save<26>();
        constant(5, -0x6438);
        c.set(26, game);
        regions = constant(27, -0x52f8);
        nations = constant(28, -0x7b44);
        options = constant(29, -0x7b1c);
        constant(30, -0x7be4);
        constant(31, -0x7be0);
        push(0x50);
    }
    bool active(Word nation) {
        const Word flag = c.u8(nation + 0x120) & 2;
        record(flag);
        return flag != 0;
    }
    void cacheRegions() {
        const Word pending = c.r(5);
        if (!c.u8(pending)) return;
        c.set({{4, 1}, {6, 0}, {8, 0}});
        for (Word i = 0; i < 34; ++i) {
            Word country = bind(7, c.u32(nations + i * 76));
            if (country && active(country))
                if (auto region = bind(7, c.u32(country + 116))) c.put8(regions + c.u32(region + 8), 1);
        }
        c.set({{6, 17 * 76}, {8, 17}});
        c.put8(pending, 0);
    }
    bool human(Word club, Word site) {
        record(byte(call(0x1014c2e0, site, {club, 1, 1, 0, 0})));
        return !(c.cr(0) & 2);
    }
    bool related(Word offset, Word site) {
        auto team = [&](Word pc) { return call(0x100ce320, pc, {c.u32(game + offset), 0, 1}); };
        return team(site) && human(team(site + 24), site + 44);
    }
    bool sameDivision() {
        const Word first = bind(5, c.u32(c.r(31))), n = bind(4, c.u32(c.r(30)));
        for (Word i = 0; i < 16; ++i) {
            const Word manager = first + (n - 1 - i) * 112;
            c.set(7, i);
            if (!manager || c.u8(manager + 107) != 1) continue;
            if (auto team = bind(6, c.u32(manager + 36))) {
                const auto league = bind(6, c.u32(team + 48));
                if (equal(league, c.u32(c.u32(game + 28) + 48)) || equal(league, c.u32(c.u32(game + 32) + 48)))
                    return true;
            }
        }
        c.set(7, 16);
        return false;
    }
    bool quick(Word site) { return !byte(call(0x10312590, site, {c.u32(options), game})); }
    bool select() {
        cacheRegions();
        record(byte(c.u8(c.toc(-0x745c))));
        if (c.cr(0) & 2) return true;
        if (human(c.u32(game + 28), 0x101ce5bc) || human(c.u32(game + 32), 0x101ce5dc) || related(28, 0x101ce5fc) ||
            related(32, 0x101ce648))
            return false;
        const Word id = bind(5, c.u32(game));
        if (equal(id, cell(-0x6960)) || equal(id, cell(-0x68bc))) return false;
        if (equal(id, cell(-0x6af4))) {
            const Word countries = cell(-0x7b98);
            c.set(4, countries + 0x120);
            if (active(countries + cell(-0x7a10) * 296) || active(countries + cell(-0x757c) * 296)) return false;
        }
        if (equal(id, cell(-0x7aa8)) && !human(c.u32(game + 28), 0x101ce72c) && !human(c.u32(game + 32), 0x101ce74c))
            return quick(0x101ce760);
        if (sameDivision()) return false;
        if ((!byte(call(0x100c7d00, 0x101ce850, {c.u32(game + 32)})) &&
             byte(call(0x1048fa30, 0x101ce868, {cell(-0x7b54), c.u32(game + 20)}))) ||
            bind(4, c.u32(game)) == cell(-0x7a2c)) {
            const Int home = Int(bind(4, c.i16(c.u32(game + 28) + 492)));
            if (signedValue(home + c.i16(c.u32(game + 32) + 492), 12000) > 12000) return false;
            return quick(0x101ce8b4);
        }
        // A missing code falls through with the callee's original byte.
        const Word code = bind(4, byte(call(0x10451800, 0x101ce8d4, {c.u32(game + 20), game})));
        Word index = code;
        for (Word i = 0; i < 34; ++i) {
            c.set({{5, (i / 2) * 152}, {6, i}});
            if (code == Word(c.i8(nations + 76 * i + 20))) {
                index = i;
                break;
            }
            if (i == 33) c.set({{5, 17 * 152}, {6, 34}});
        }
        record(index);
        if (!index || signedValue(bind(4, index), 1) == 1) return false;
        if (index >= 3 && index <= 7) {
            auto region = bind(4, c.u32(c.u32(game + 20) + 4));
            if (region) {
                record(byte(c.u8(regions + c.u32(region + 8))));
                if (!(c.cr(0) & 2)) return false;
            }
        }
        if (Int(index) >= 0)
            if (auto country = c.u32(nations + index * 76); country && active(country)) return false;
        return quick(0x101ce9dc);
    }
};
inline void simulateFixture(State& s, Port* port) {
    Simulation f(s, port);
    f.finish<26>(0x50, f.select());
}
} // namespace cm::aot::match_day

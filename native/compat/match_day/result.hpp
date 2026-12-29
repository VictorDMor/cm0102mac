#pragma once
#include "day.hpp"

namespace cm::aot::match_day {
struct Result : DayCall {
    const Word row = c.r(4);
    Word competitions, calendar, game, summary;
    Result(State& s, Port* port) : DayCall(s, 0x101cd880, port) {
        save<25>();
        c.set(25, row);
        competitions = constant(30, -0x7b5c);
        calendar = constant(31, -0x7a60);
        constant(27, -0x7ba8);
        constant(26, -0x52f0);
        push(0xe0);
        c.put16(local(56), c.u16(global(-0x391c)));
    }
    void copyBack() {
        const Word dest = c.u32(row);
        for (Word i = 0; i < 36; i += 4) c.put32(dest + i, c.u32(row + 4 + i));
        for (Word i = 36; i < 58; i += 2) c.put16(dest + i, c.u16(row + 4 + i));
        for (Word i = 58; i < 78; ++i) c.put8(dest + i, c.u8(row + 4 + i));
        c.put16(dest + 78, c.u16(row + 82));
        game = bind(29, c.u32(row));
        summary = bind(28, c.u32(row + 96));
    }
    void lookup() {
        for (Word side = 0; side < 2; ++side) {
            c.set(27, side);
            // Both branches of the original load the away team here.
            const Word team = bind(26, c.u32(game + 32));
            if (!team || !byte(call(0x1014c2e0, 0x101cdaa0, {team, 0, 1, 0, 0}))) continue;
            const Word league = c.u32(team + 48);
            if (!league) continue;
            const Word id = bind(4, c.u32(league));
            if (id != c.u32(game)) continue;
            const Word competition = c.u32(game + 20), table = bind(5, c.u32(competitions));
            const Word item = c.u32(table + 4 * c.u32(competition));
            if (!item || !c.u32(item + 8)) continue;
            const Word info = call(0x10459b50, 0x101cdb00, {c.u32(c.u32(table + 4 * id) + 8), team});
            if (info && Int(c.u32(info + 48)) > 1) c.put8(local(56) + side, c.u32(info + 48));
        }
        c.set(27, 2);
    }
    void reschedule() {
        const auto pending = local(100);
        call(0x10739ef0, 0x101cdb48, {pending, row + 4, 80});
        const Word bits = bind(5, c.u8(pending + 79) & ~12u);
        const Word object = c.toc(-0x7aac);
        c.put8(pending + 67, 255);
        const Word schedule = c.u32(object);
        c.put8(pending + 79, bits);
        for (Word i : {68, 69, 70, 73, 74, 72, 71}) c.put8(pending + i, 255);
        call(0x104353f0, 0x101cdb98, {schedule, row + 4, Word(c.u8(game + 79) >> 2) & 3});
        call(0x10489900, 0x101cdba4, {c.u32(calendar), pending});
        call(0x104888f0, 0x101cdbb4, {c.u32(calendar), pending, 1});
    }
    void notify(Word object, Word site) {
        c.set(12, c.u32(c.u32(object) + 12));
        call(0x10781320, site, {object, game, summary});
        c.set(2, c.u32(local(20)));
    }
    bool file() {
        if (!row) {
            alert(c.r(26), c.r(27), 0x730, 0x44, 0x3c, 0x101cd8c4);
            c.put8(constant(4, -0x7bac), 0);
            return false;
        }
        copyBack();
        if (c.u32(game + 20)) {
            lookup();
            if (c.i8(row + 71) == -3)
                reschedule();
            else
                notify(c.u32(c.u32(competitions) + 4 * c.u32(game)), 0x101cdbdc);
        }
        c.put8(constant(5, -0x6434), 1);
        call(0x101ced90, 0x101cdbf8, {game, summary});
        call(0x101cfe30, 0x101cdc00, {game});
        auto send = [&](Int slot, Word target, Word site) { call(target, site, {cell(slot), game, summary}); };
        send(-0x7b7c, 0x1007c4e0, 0x101cdc14);
        send(-0x7aa4, 0x100e6e90, 0x101cdc28);
        if (c.i8(row + 71) != -3) send(-0x7a64, 0x102ac130, 0x101cdc4c);
        send(-0x7ba0, 0x10186fc0, 0x101cdc60);
        if (signedValue(c.i8(row + 71), -3) == -3) return true;
        if (bind(4, c.u32(game)) != cell(-0x7aa8)) notify(cell(-0x7b34), 0x101cdca8);
        send(-0x7b3c, 0x103024a0, 0x101cdcc0);
        send(-0x7b40, 0x103e8d30, 0x101cdcd4);
        send(-0x7afc, 0x1000eb40, 0x101cdce8);
        send(-0x7b48, 0x10381630, 0x101cdcfc);
        send(-0x7bb4, 0x104363e0, 0x101cdd10);
        send(-0x79f0, 0x1019e8f0, 0x101cdd24);
        send(-0x7ab8, 0x100f8780, 0x101cdd38);
        send(-0x7b1c, 0x10311840, 0x101cdd4c);
        call(0x101d0de0, 0x101cdd64, {c.u32(game + 28), c.u32(game + 32), game, c.u8(local(56)), summary});
        call(0x101d0de0, 0x101cdd7c, {c.u32(game + 32), c.u32(game + 28), game, c.u8(local(57)), summary});
        return true;
    }
};
inline void fileResult(State& s, Port* port) {
    Result f(s, port);
    f.finish<25>(0xe0, f.file());
}
} // namespace cm::aot::match_day

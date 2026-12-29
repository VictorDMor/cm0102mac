#pragma once
#include "draw.hpp"

namespace cm::aot::match_day {
struct Reactions : Drawing {
    const Word team = c.r(3), opponent = c.r(4), game = c.r(5), factor = c.r(6), summary = c.r(7);
    Reactions(State& s, Port* port) : Drawing(s, 0x101d0de0, port) {
        save<13>();
        c.set({{28, team}, {13, opponent}, {29, game}, {30, factor}, {31, summary}});
        loadPool<23>();
        constant(24, -0x52fc);
        constant(25, -0x7b3c);
        constant(26, -0x7b7c);
        constant(27, -0x7be4);
        constant(15, -0x7be0);
        constant(14, -0x7bac);
        constant(16, -0x7ba8);
        constant(17, -0x52f0);
        push(0x120);
    }
    void problem(Word line, Word name, Word ext, Word site) {
        alert(c.r(17), c.r(16), line, name, ext, site);
        c.put8(c.r(14), 0);
    }
    bool available(Word person, Word site) {
        const auto status = call(0x10082f20, site, {c.u32(c.r(26)), person});
        return status && !c.u32(status + 80);
    }
    bool firstTeam() const { return c.u8(game + 64) && c.u8(game + 65); }
    bool winners() {
        for (Word i = 0; i < 50; ++i) {
            c.set({{17, i}, {19, i * 4}});
            const auto person = bind(16, c.u32(team + 152 + i * 4));
            if (!person || !available(person, 0x101d1030)) continue;
            const auto player = c.u32(person + 20);
            if (!player || c.i16(player + 10) <= 4250 || c.i8(person + 101) <= 5 || c.i8(person + 99) <= 15 ||
                c.i8(person + 100) <= 10 || Int(byte(factor)) <= 2)
                continue;
            // A signed byte above two always takes the short, nonzero draw.
            const Int bound = Int(bind(18, byte(factor)));
            const Word chance = bind(14, draw<23>(0x101d10c8, bound));
            if (!chance) continue;
            call(0x100ec760, 0x101d120c, {person, team, opponent, Word(bound)});
            return true;
        }
        c.set(19, 200);
        return false;
    }
    void lineup() {
        const auto side = bind(13, c.u32(team) == c.u32(summary) ? 0 : 0x664);
        for (Word i = 0; i < 20; ++i) {
            const auto offset = bind(14, i * 76);
            c.set(17, i);
            const Word slot = bind(3, summary + side + offset);
            const Word id = bind(4, c.u32(slot + 404));
            if (id == Word(-1) || !c.u8(slot + 466)) continue;
            const auto person = bind(16, bind(3, c.u32(c.r(15))) + id * 112);
            if (!c.u32(person + 20)) continue;
            if (person && Int(bind(3, c.u32(person))) >= Int(c.u32(c.r(27)))) continue;
            if (std::int8_t(c.i16(person + 92)) > 20 || !available(person, 0x101d12b4) || !firstTeam()) continue;
            const auto comp = bind(3, c.u32(game + 20));
            if (!comp || comp != c.u32(team + 48) || byte(call(0x100c7d00, 0x101d1300, {team})) ||
                c.i8(person + 101) <= 15)
                continue;
            advance<23>(0x101d133c);
            const auto cursor = c.u32(c.r(23));
            const auto value = bind(5, c.i8(person + 99));
            const auto sum = bind(4, c.u16(cursor) + c.u32(c.r(20)));
            const auto limit = bind(3, random::bounded(sum, 5));
            if (Int(value) <= Int(limit) + 10) continue;
            const auto player = bind(3, c.u32(person + 20));
            if (!player || c.i16(player + 10) >= 4250) continue;
            if (half(call(0x10305700, 0x101d13b0, {c.u32(c.r(25)), person, team}))) continue;
            call(0x100eccb0, 0x101d13c4, {person, team});
            record(byte(call(0x100da0b0, 0x101d13d0, {person, team})));
            if (c.cr(0) & 2) call(0x100da110, 0x101d13e8, {person, team, 1});
            return;
        }
        signedValue(20, 20);
    }
    void react() {
        if (!team) return problem(0xc36, 0x90, 0x48, 0x101d0e4c);
        if (!game) return problem(0xc3b, 0x70, 0x40, 0x101d0ea8);
        if (!opponent) return problem(0xc40, 0x50, 0x38, 0x101d0f04);
        if (equal(c.u32(team + 144))) return;
        if (!byte(call(0x1014c2e0, 0x101d0f60, {team, 0, 1, 0, 0})) && c.i16(team + 492) < 4750) {
            advance<23>(0x101d0f98);
            const auto at = bind(5, c.u32(c.r(23)));
            const auto sum = bind(4, bind(3, c.u16(at)) + c.u32(c.r(20)));
            c.set(3, Int(sum) < 0);
            record(random::bounded(sum, 100));
            if (!(c.cr(0) & 2)) return;
        }
        if (byte(call(0x101d1420, 0x101d0fdc, {game, team})) && firstTeam() &&
            !byte(call(0x100c7d00, 0x101d1004, {team})) && winners())
            return;
        lineup();
    }
};
inline void playerReactions(State& s, Port* port) {
    Reactions f(s, port);
    f.react();
    f.finish<13>(0x120, f.c.r(3));
}
} // namespace cm::aot::match_day

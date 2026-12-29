#pragma once
#include "draw.hpp"

namespace cm::aot::match_day {
struct Ratings : Drawing {
    const Word game = c.r(3), summary = c.r(4);
    Word constants, league = 0, team, person, slot, side;
    Ratings(State& s, Port* port) : Drawing(s, 0x101ced90, port) {
        c.set(0, c.lr());
        c.put_f64(c.sp() - 8, c.f(31));
        constant(5, -0x7a64);
        c.put_f64(c.sp() - 16, c.f(30));
        for (unsigned i = 13; i < 32; ++i) c.put32(c.sp() - 16 - (32 - i) * 4, c.r(i));
        c.set({{16, game}, {17, summary}});
        loadPool<30>();
        constants = constant(31, -0x52fc);
        constant(14, -0x7b3c);
        push(0xd0);
    }
    void leave() {
        c.set(0, c.u32(local(0xd8)));
        c.set(1, local(0xd0));
        c.set_f(31, c.f64(c.sp() - 8));
        c.set_f(30, c.f64(c.sp() - 16));
        c.set_lr(c.r(0));
        for (unsigned i = 13; i < 32; ++i) c.set(i, c.u32(c.sp() - 16 - (32 - i) * 4));
        c.finish();
    }
    double number(Word slot) const { return c.f64(constants + slot); }
    double decimal(Word slot, Word value) { return biased(slot, value) - number(72); }
    Word player() const { return c.u32(person + 20); }
    double average() {
        const Word data = c.u32(c.r(14));
        const auto samples = c.f64(data + 24);
        return samples == number(32) ? number(24) : c.f64(data + 16) / samples;
    }
    double rating(Word kind, Word site) {
        call(0x10458280, site, {league, player(), kind});
        return c.f(1);
    }
    Int margin() {
        const Word ours = bind(4, c.u8(side + 288) + c.u8(side + 289));
        const Word other = bind(5, summary + (c.r(23) ? 0 : 0x664));
        return Int(ours - c.u8(other + 288) - c.u8(other + 289));
    }
    bool outstanding() {
        const Int current = c.i16(slot + 460);
        if (current <= 5000) return false;
        const Int base = c.i16(side + 402);
        c.set({{4, Word(base) ^ 0x80000000}, {5, 0x43300000}});
        const double expected = number(0) * decimal(88, base);
        if (decimal(96, current) > expected) return true;
        const double second = number(8) * decimal(96, base);
        if (decimal(88, c.i16(slot + 464)) > second) return true;
        const double last = number(16) * decimal(96, base);
        return decimal(88, c.i16(player() + 4)) > last;
    }
    void lowRating() {
        if (!league || c.u32(game + 20) != c.u32(team + 48) || c.u8(summary + 76)) return;
        const Word status = bind(15, call(0x10082f90, 0x101cef04, {cell(-0x7b7c), person, team}));
        c.set_f(30, rating(1, 0x101cef18));
        c.set_f(31, rating(17, 0x101cef2c));
        if (!status) return;
        const Word kind = c.u8(status + 96) & 15;
        if (kind < 1 || kind > 3) return;
        const Word choice = bind(15, call(0x1036d240, 0x101cef7c, {c.u32(cell(-0x7b40) + 2440), team, person, 0, 0}));
        if (!byte(call(0x1014c2e0, 0x101cef98, {team, 0, 1, 0, 0})) && (!choice || c.u32(choice + 16) != c.u32(person)))
            return;
        if (!outstanding() || c.u8(slot + 457) > 6 || margin() > 0) return;
        advance<30>(0x101cf0e0);
        const Word at = bind(3, c.u32(c.r(30)));
        const Word sum = bind(5, bind(6, c.u16(at)) + c.u32(c.r(27)));
        const Word threshold = bind(4, random::bounded(sum, 10));
        if (c.f(30) <= decimal(88, threshold + 5)) return;
        advance<30>(0x101cf15c, true);
        const auto trial = bind(4, sample<30>());
        if (c.i8(player() + 69) >= random::bounded(trial, 10)) return;
        const auto mean = average();
        if (c.f(31) >= mean + number(40) || c.f(31) <= mean - number(40)) return;
        call(0x10649fb0, 0x101cf224, {cell(-0x7b94), person, team, 17, game, 0});
    }
    void highRating() {
        if (!byte(c.r(13)) || !league || c.u8(summary + 76)) return;
        c.set_f(30, rating(1, 0x101cf250));
        if (c.u8(slot + 457) < 9 || margin() < 0) return;
        advance<30>(0x101cf2b8);
        const auto sum = bind(4, bind(5, c.u16(c.u32(c.r(30)))) + c.u32(c.r(27)));
        if (c.f(30) <= decimal(88, random::bounded(sum, 5) + 2) || c.r(18)) return;
        c.set_f(30, average());
        advance<30>(0x101cf364);
        const Word value = bind(7, sample<30>());
        c.set(6, Int(value) < 0);
        const auto bonus = bind(15, random::bounded(value, 9));
        const auto score = rating(17, 0x101cf3a8);
        const auto limit = (number(48) + c.f(30)) + decimal(88, bonus) / number(56);
        if (score <= limit) return;
        call(0x1067e210, 0x101cf3fc, {cell(-0x7b94), person, team, 52, game});
        c.set(18, 1);
    }
    bool passes(Word site, Int limit) {
        advance<30>(site + 4);
        const auto at = bind(5, c.u32(c.r(30)));
        const auto sum = bind(4, c.u16(at) + c.u32(c.r(27)));
        return random::bounded(sum, limit) == 0;
    }
    void updatePlayer() {
        c.put8(player() + 69, c.u8(slot + 453));
        c.put16(player() + 10, c.u16(slot + 460));
        c.put16(player() + 8, c.u16(slot + 462));
        c.put16(player() + 12, c.u16(slot + 464));
        const Word clubs = bind(5, cell(-0x7be8));
        const Word home = bind(4, c.u32(clubs + c.u32(summary) * 584 + 44));
        if (home != c.u32(clubs + c.u32(summary + 4) * 584 + 44) || !c.u8(slot + 449)) return;
        const auto values = constant(7, -0x5300);
        c.set_f(1, c.f32(values));
        call(0x10303560, 0x101cf488, {c.u32(c.r(14)), player(), 6, 11});
        if (c.f(1) == c.f32(c.toc(-0x5300) + 4)) return;
        const auto origin = c.u32(person + 12);
        if (!origin) return;
        const auto nation = bind(5, c.u32(team + 44));
        if (!nation || c.i8(origin + 280) == c.i8(nation + 280) || !player() || c.i16(player() + 10) <= 5750 ||
            c.i8(person + 99) <= 10 || c.i8(person + 101) >= 15 ||
            (c.i8(person + 104) >= 10 && c.i8(person + 105) >= 10))
            return;
        if (!(bind(4, c.u32(origin + 104)) == cell(-0x7a00) && passes(0x101cf554, 3)) && !passes(0x101cf5ac, 10))
            return;
        const auto status = bind(15, call(0x10082f90, 0x101cf5fc, {cell(-0x7b7c), person, team}));
        if (status && !(call(0x1037fa70, 0x101cf608) & 32)) call(0x1037f8a0, 0x101cf61c, {status, 32});
    }
    void staff() {
        side = bind(4, summary + c.u32(local(104)));
        c.set({{9, 0}, {10, 0}});
        const auto id = bind(3, c.u32(side + 392));
        if (Int(id) < 0) return;
        const auto manager = bind(7, cell(-0x7be0) + id * 112);
        Word change[3]{};
        constexpr Word fields[]{42, 40, 44};
        if (manager && c.u32(manager + 28)) {
            for (Word i = 0; i < 3; ++i) {
                const Word p = c.u32(manager + 28) + fields[i];
                const Word target = c.i16(side + 396 + 2 * i);
                change[i] = half(target - c.i16(p));
                c.put16(p, target);
            }
            c.set({{9, change[1]}, {10, change[2]}});
        }
        for (int j = -1; j < 5; ++j) {
            const auto colleague = bind(8, c.u32(team + (j < 0 ? 148 : 352 + 4 * j)));
            if (!colleague || colleague == manager || !c.u32(colleague + 28)) continue;
            for (Word i = 0; i < 3; ++i) {
                constexpr Word scratch[]{88, 80, 64};
                const auto value = number(64) * decimal(scratch[i], change[i]);
                constexpr Word converted[]{96, 72, 56};
                const auto delta = truncate(converted[i], value);
                const auto dest = c.u32(colleague + 28) + fields[i];
                c.put16(dest, c.i16(dest) + delta);
                const auto address = c.u32(colleague + 28) + fields[i];
                const auto clamped = std::clamp<Int>(c.i16(address), 1, 10000);
                c.put16(address, bind(i == 2 ? 8 : 15, clamped));
            }
        }
        c.set({{5, 5}, {6, 5}});
    }
    void apply() {
        const auto eligible = call(0x102aed80, 0x101cedd4, {c.u32(c.r(5)), c.u32(game + 20)});
        c.set({{13, eligible}, {18, 0}, {19, 0}});
        if (c.u8(constant(4, -0x797c)))
            if (Word handler = cell(-0x7978)) call(0x106fdb30, 0x101cee0c, {handler, game, summary});
        if (Int(c.u32(game)) >= 0) league = bind(19, c.u32(c.u32(cell(-0x7b5c) + 4 * c.u32(game)) + 8));
        c.put32(local(104), 0);
        for (Word i = 0; i < 2; ++i) {
            c.set(23, i);
            team = bind(20, cell(-0x7be8) + c.u32(summary + i * 4) * 584);
            side = bind(24, summary + c.u32(local(104)));
            for (Word j = 0; j < 20; ++j) {
                c.set({{22, j}, {26, j * 76}});
                slot = bind(25, side + j * 76);
                const Word id = c.u32(slot + 404);
                if (id == Word(-1)) continue;
                person = bind(21, cell(-0x7be0) + id * 112);
                if (!player() || (person && Int(bind(4, c.u32(person))) >= Int(cell(-0x7be4)))) continue;
                lowRating();
                highRating();
                updatePlayer();
            }
            staff();
            c.put16(team + 492, c.u16(side + 402));
            c.put32(local(104), bind(3, c.u32(local(104)) + 0x664));
        }
        signedValue(2, 2);
        leave();
    }
};
inline void reportFixture(State& s, Port* port) {
    Ratings(s, port).apply();
}
} // namespace cm::aot::match_day

#pragma once
#include "draw.hpp"

namespace cm::aot::match_day {
// Pending incidents are consumed in list order. Advancing even a single
// extra draw changes subsequent matches in a career.
struct Incidents : DayCall {
    const Word game = c.r(3);
    Word incident, club, person, status, kind;
    Incidents(State& s, Port* port) : DayCall(s, 0x101cfe30, port) {
        save<13>();
        constant(16, -0x6428);
        c.set(28, game);
        constant(23, -0x7b94);
        constant(29, -0x7b90);
        constant(27, -0x7b8c);
        constant(26, -0x7b88);
        constant(30, -0x7b84);
        constant(25, -0x52fc);
        constant(13, -0x7be8);
        constant(17, -0x79f0);
        constant(18, -0x7b7c);
        constant(24, -0x7be0);
        push(0xa0);
    }
    Word sample(Word site) {
        const auto next = bind(3, c.u32(c.r(30)) + 2);
        const auto end = c.u32(c.r(26));
        c.put32(c.r(30), next);
        if (next > end) {
            c.put32(c.r(30), c.r(27));
            c.put32(c.r(29), call(0x1077b770, site) & 0xffff);
        }
        return c.u16(c.u32(c.r(30))) + c.u32(c.r(29));
    }
    Int personal(Word offset, unsigned reg, unsigned out, Word site) {
        // Every limit here is a signed byte. A zero limit consumes no draw.
        const Int limit = Int(bind(reg, c.i8(person + offset)));
        const auto value = limit ? random::bounded(sample(site), limit) : 0;
        c.set(out, value);
        return value;
    }
    Int threshold(Word site, Int limit) {
        const auto sum = sample(site);
        if (limit != 8) c.set({{4, sum}, {5, c.u32(c.r(30))}});
        return random::bounded(sum, limit);
    }
    Word staff(Word slot = 0) const { return c.u32(c.r(24)) + c.u32(incident + slot) * 112; }
    bool lookup(Word site, unsigned who = 15, unsigned result = 14) {
        person = bind(who, staff());
        status = bind(result, call(0x10082f90, site, {c.u32(c.r(18)), person, club}));
        return status != 0;
    }
    void message(Word site) { call(0x10649fb0, site, {c.u32(c.r(23)), person, club, kind, game, 0}); }
    void flag(Word mask, Word site) { call(0x1037fa80, site, {status, mask, 0}); }
    void type19() {
        if (!lookup(0x101cff30)) return;
        constexpr Word mask = 0x02000000;
        if (!c.u32(incident + 8)) {
            if (call(0x1037fa70, 0x101cff48) & 64) call(0x1037fa50, 0x101cff5c, {status, 64});
            if (c.u32(status + 80) & mask) call(0x1037f7d0, 0x101cff78, {status, mask});
            return;
        }
        const bool existing = call(0x1037fa70, 0x101cff80) & 64;
        if ((existing && c.i8(person + 103) < 6) || !personal(103, 20, 21, 0x101cffcc)) {
            message(0x101d0118);
            if (!(c.u32(status + 80) & mask)) flag(mask, 0x101d0138);
        } else if (!(call(0x1037fa70, 0x101d0144, {status}) & 64))
            call(0x1037f8a0, 0x101d0158, {status, 64});
    }
    void type10() {
        if (!lookup(0x101d0184)) return;
        flag(0x04000000, 0x101d019c);
        if (!c.u32(person + 20)) return;
        const Int value = personal(105, 20, 21, 0x101d01dc);
        if (value >= threshold(0x101d0324, 5) && !byte(call(0x10658480, 0x101d0370, {c.u32(c.r(23)), person})) &&
            c.u32(status + 80) == 0x04000000)
            return;
        const Int amount = random::bounded(bind(4, sample(0x101d03a8)), 2000);
        if (Int(bind(5, c.i16(c.u32(person + 20) + 10))) > 4500 + amount) message(0x101d0410);
    }
    void penalize(Word field, Word amount) {
        const Word data = bind(6, c.u32(c.r(17)));
        if (!club) return;
        const auto address = c.u32(data) + 76 * c.u32(club) + field;
        c.put16(address, c.i16(address) - amount);
        const auto base = bind(4, c.u32(data)), offset = bind(5, 76 * c.u32(club) + field);
        c.put16(base + offset, std::clamp<Int>(c.i16(base + offset), 1, 10000));
    }
    void type30() {
        if (!lookup(0x101d0464)) return;
        const Int value = personal(102, 15, 21, 0x101d04a0);
        if (value < threshold(0x101d05e8, 10)) flag(0x40000, 0x101d063c);
        call(0x10655d60, 0x101d064c, {c.u32(c.r(23)), incident, game});
        if (!byte(call(0x1014c2e0, 0x101d0664, {club, 1, 1, 0, 0}))) {
            const auto coach = c.u32(club + 144);
            if (coach && c.u32(coach + 28) && c.i8(c.u32(coach + 28) + 52) > 15) {
                call(0x100d9b80, 0x101d06ac, {coach, staff(), 1});
                penalize(10, 50);
                return;
            }
        }
        penalize(10, 75);
        penalize(12, 75);
    }
    void other() {
        if (!lookup(0x101d07f4, 21, 20)) return;
        const Int age = std::int8_t(c.i16(person + 92));
        auto trial = [&](Word first, Word second, Int bound, Word apply) {
            const Int value = personal(102, 15, 14, first);
            if (value < threshold(second, bound)) flag(0x40000, apply);
        };
        if (age < 24 && c.i8(person + 103) < 15)
            trial(0x101d0850, 0x101d0998, 15, 0x101d09f0);
        else if (age < 32)
            trial(0x101d0a34, 0x101d0b7c, 8, 0x101d0bc4);
        else
            trial(0x101d0bfc, 0x101d0d44, 6, 0x101d0d94);
        message(0x101d0db0);
    }
    void process() {
        const auto clubs = bind(4, c.u32(c.r(13)));
        club = bind(31, clubs + c.u32(incident + 4) * 584);
        if (club != c.u32(game + 28) && club != c.u32(game + 32)) return;
        if (byte(call(0x100c7d00, 0x101cfec8, {club}))) return;
        kind = bind(22, c.i16(incident + 20));
        switch (kind) {
        case 130:
            call(0x106a1f00, 0x101cff04, {c.u32(c.r(23)), staff(), staff(24), game});
            break;
        case 19:
            type19();
            break;
        case 10:
            type10();
            break;
        case 11:
            call(0x105d0ca0, 0x101d0438, {staff(), club, game});
            break;
        case 30:
            type30();
            break;
        default:
            other();
        }
    }
    void run() {
        const Word list = bind(3, c.u32(c.r(16)));
        if (equal(list)) return;
        c.put32(list + 12, c.u32(list + 4));
        for (Word i = 0;; ++i) {
            c.set(19, i);
            const Word current = bind(3, c.u32(c.r(16)));
            const Int size = c.i16(current);
            if (signedValue(i, size) >= size) return;
            incident = bind(20, call(0x10738e00, 0x101cfe90));
            record(incident);
            if (!incident) return;
            process();
        }
    }
};
inline void reportResults(State& s, Port* port) {
    Incidents f(s, port);
    f.run();
    f.finish<13>(0xa0, f.c.r(3));
}
} // namespace cm::aot::match_day

#pragma once
#include "destinations.hpp"

namespace cm::aot::player_search {
struct Schedule : Destination {
    using Destination::Destination;
    Assignment list() const { return {c.r(30)}; }
    Word at(Word index) const { return c.sp() + index; }
    Word name() const { return list().base + 14; }

    bool inRange(Word value, int slot) {
        c.compare(0, Int(value), 0);
        if (Int(value) < 0) return false;
        const Int limit = keep(0, c.u32(load(3, slot)));
        c.compare(0, Int(value), limit);
        return Int(value) < limit;
    }
    void location(Word nation, Word region, Word competition) {
        const auto a = list();
        if (nation == Word(-1)) c.set(0, -1);
        c.put32(a.nation(), nation);
        if (nation != Word(-1)) c.set(0, -1);
        c.put8(a.region(), region);
        c.put32(a.competition(), competition);
    }
    void label(Word back, Word format, Word code) {
        invoke<0x10727890>(back, {name(), c.r(29) + format, code, code, at(220)});
    }
    void issue(Word line, Word split, Word field, Word suffix) {
        alert(line, split, field, suffix, 29, 28);
        reject(c.r(27));
    }

    void delayed(Word date, Word refill, Word back) {
        advance<24>(refill);
        const Word pool = keep(4, c.u32(c.r(24)));
        c.set(3, 0x55550000);
        const Word salt = keep(5, c.u32(c.r(21)));
        c.set(0, 0x55555556);
        const Word draw = keep(6, c.u16(pool)) + salt;
        const Word days = keep(0, Int(draw) % 3 + 1);
        c.set(6, draw);
        invoke<0x10717890>(back, {date, c.r(20), days});
    }
    void publish(Word date, bool nextDay = false) {
        const auto to = list().base + 432;
        const Word year = keep(3, c.u16(date + 2));
        c.set(0, nextDay);
        c.put16(to + 2, year);
        c.put16(to, keep(3, c.i16(date)));
        c.put8(to + 4, keep(3, c.u8(date + 4)));
        c.put8(list().base + 440, nextDay);
    }
    void copyDate(Word to, Word from) {
        c.put16(to + 2, keep(0, c.u16(from + 2)));
        c.put16(to, keep(0, c.i16(from)));
        c.put8(to + 4, keep(0, c.u8(from + 4)));
    }
    void country(Word id) {
        const Word offset = keep(15, id * 296);
        const Word table = keep(0, c.u32(c.r(25)));
        invoke<0x10168a00>(0x102ebfc8, {table + offset, at(220), 200, 1});
        const Word current = keep(0, c.u32(c.r(25)));
        c.set({{3, name()}, {4, c.r(29) + 37}, {7, at(220)}});
        const Word nation = keep(5, current + offset);
        label(0x102ebfec, 37, c.i8(nation + 277));
        location(id, -1, -1);
        delayed(at(132), 0x102ec01c, 0x102ec064);
        publish(at(132));
    }
    void area(Word region) {
        invoke<0x10167590>(0x102ec0b0, {region, at(220), 200, 1});
        label(0x102ec0c8, 67, 100);
        location(-1, region, -1);
        delayed(at(124), 0x102ec0f8, 0x102ec140);
        publish(at(124));
    }

    // The first and last fixtures bound the scouting window. The
    // competition service supplies a temporary array of 20-byte records.
    void fixtures(Word id) {
        const auto a = list();
        c.set(0, -1);
        const Word comps = load(3, -0x7b5c);
        c.put32(a.nation(), -1);
        c.set(4, at(56));
        c.put8(a.region(), -1);
        c.put32(a.competition(), id);
        const Word index = keep(0, c.u32(a.competition()));
        const Word table = keep(3, c.u32(comps));
        const Word entry = keep(0, index * 4);
        const Word games = invoke<0x10450ee0>(0x102ec1e4, {c.u32(table + entry)});
        c.set({{0, games}, {3, at(116)}, {15, games}});
        const Word firstYear = keep(0, c.i16(games + 14));
        c.set(4, c.i16(games + 12));
        c.set(5, firstYear & 65535);
        invoke<0x107156b0>(0x102ec200);
        const Word year = keep(0, c.u16(at(118)));
        c.set(3, at(108));
        c.put16(a.base + 446, year);
        c.put16(a.base + 444, keep(0, c.i16(at(116))));
        c.put8(a.base + 448, keep(0, c.u8(at(120))));
        const Word end = keep(4, games + keep(0, c.u32(at(56)) * 20));
        const Word lastYear = keep(0, c.i16(end - 6));
        c.set(4, c.i16(end - 8));
        c.set(5, lastYear & 65535);
        invoke<0x107156b0>(0x102ec238);
        const Word finalYear = keep(0, c.u16(at(110)));
        c.set(3, games);
        c.put16(a.base + 454, finalYear);
        c.put16(a.base + 452, keep(0, c.i16(at(108))));
        c.put8(a.base + 456, keep(0, c.u8(at(112))));
        invoke<0x10775170>(0x102ec258);
    }
    bool tooEarly(Word first, Word scheduled) {
        const Word date = keep(3, c.u32(first));
        const Word tail = keep(0, c.u32(first + 4));
        c.put32(at(60), date);
        const Word year = keep(3, c.u16(scheduled + 2));
        const Word lower = keep(4, c.u16(at(62)));
        c.put32(at(64), tail);
        c.compare_logical(0, lower, year);
        if (lower != year) return flag(lower > year);
        const Int day = keep(4, c.i16(at(60)));
        const Int target = keep(0, c.i16(scheduled));
        const Word diff = Word(day) ^ Word(target);
        carry(diff, 1);
        c.set(3, Int(diff) >> 1);
        return flag(day > target);
    }
    void competition(Word id) {
        const Word offset = keep(15, id * 108);
        const Word table = keep(0, c.u32(c.r(19)));
        invoke<0x1077dbf0>(0x102ec194, {at(220), table + offset + 26});
        const Word current = keep(0, c.u32(c.r(19)));
        c.set({{3, name()}, {4, c.r(29) + 97}, {7, at(220)}});
        const Word comp = keep(5, current + offset);
        label(0x102ec1b8, 97, c.i8(comp + 106));
        fixtures(id);
        delayed(at(100), 0x102ec278, 0x102ec2c0);
        const Word scheduled = list().base + 432, start = list().base + 444;
        const Word year = keep(0, c.u16(at(102)));
        c.set({{3, at(92)}, {4, start}, {5, 2}});
        c.put16(scheduled + 2, year);
        c.put16(scheduled, keep(0, c.i16(at(100))));
        c.put8(scheduled + 4, keep(0, c.u8(at(104))));
        invoke<0x10717b20>(0x102ec2e8);
        if (tooEarly(at(92), scheduled)) {
            invoke<0x10717b20>(0x102ec354, {at(84), start, 2});
            copyDate(scheduled, at(84));
        }
        c.put8(list().base + 440, keep(0, 0));
    }
    bool select() {
        const auto a = list();
        if (!present(resolve(a, c.r(26), 0x102ebf00, 0))) return false;
        const Word scope = keep(0, c.u8(a.scope()));
        c.compare(0, scope, 4);
        if (scope != 4) {
            issue(0x189, 0x102ebf54, 188, 148);
            return false;
        }
        if (inRange(c.r(31), -0x7b04)) country(c.r(31));
        else {
            const Int region = keep(0, std::int8_t(c.r(15)));
            c.compare(0, region, 1);
            if (region >= 1) c.compare(0, region, 14);
            if (region >= 1 && region <= 14) area(c.r(15));
            else if (inRange(c.r(16), -0x7b64)) competition(c.r(16));
            else if (flag(c.r(17))) {
                invoke<0x10727890>(0x102ec38c, {name(), c.r(29) + 127});
                location(-1, -1, -1);
                c.put8(a.regional(), c.r(17));
                delayed(at(76), 0x102ec3c0, 0x102ec408);
                publish(at(76));
            } else if (flag(c.r(18))) {
                invoke<0x10727890>(0x102ec440, {name(), c.r(29) + 140});
                c.set({{0, Word(-1)}, {4, c.r(20)}});
                c.put32(a.nation(), -1);
                c.set({{3, at(68)}, {5, 1}});
                c.put8(a.region(), -1);
                c.put32(a.competition(), -1);
                c.put8(a.special(), c.r(18));
                invoke<0x10717890>(0x102ec464);
                publish(at(68), true);
            } else {
                issue(0x218, 0x102ec4a0, 156, 140);
                return false;
            }
        }
        invoke<0x102ede00>(0x102ec4e8, {a.base});
        invoke<0x103172f0>(0x102ec4f0, {a.base + 512});
        return true;
    }
};

inline void schedule(State& s, Port* port) {
    Schedule f(s, 0x102ebe80, port);
    auto& c = f.c;
    f.save<15>();
    f.load(19, -0x7bbc);
    c.set(30, c.r(3));
    f.load(20, -0x7b80);
    c.set(31, c.r(4));
    for (unsigned i = 0; i < 4; ++i) {
        f.load(21 + i, -0x7b90 + int(i) * 4);
        c.set(15 + i, c.r(5 + i));
    }
    f.load(25, -0x7b98);
    f.load(26, -0x7be0);
    f.load(27, -0x7bac);
    f.load(28, -0x7ba8);
    f.load(29, -0x5078);
    f.push(0x1f0);
    f.finish<15>(0x1f0, f.select());
}
} // namespace cm::aot::player_search

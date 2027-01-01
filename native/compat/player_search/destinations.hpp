#pragma once
#include "records.hpp"

namespace cm::aot::player_search {
struct Destination : Storage {
    using Storage::Storage;

    bool assigned(Assignment a, Word staff, Word back) {
        const Word mode = keep(0, c.u8(a.scope()));
        c.compare(0, mode, 4);
        return mode == 4 && present(resolve(a, staff, back, 0));
    }
    bool specified(Word field, unsigned reg = 0, bool byte = false) {
        const Int value = keep(reg, byte ? c.i8(field) : c.i32(field));
        c.compare(0, value, -1);
        return value >= 0;
    }
    bool selected(Assignment a) {
        return specified(a.club()) || specified(a.nation()) || specified(a.region(), 0, true) ||
               specified(a.competition()) || flag(c.u8(a.regional())) || flag(c.u8(a.special()));
    }
    void publish(Assignment a) {
        const Word club = keep(0, c.u32(a.club()));
        c.set(3, 1);
        c.put32(c.r(24), club);
        c.put32(c.r(25), keep(0, c.u32(a.nation())));
        c.put8(c.r(26), keep(0, c.u8(a.region())));
        c.put32(c.r(27), keep(0, c.u32(a.competition())));
        c.put8(c.r(28), keep(0, c.u8(a.regional())));
        c.put8(c.r(29), keep(0, c.u8(a.special())));
    }
};

inline void clearDestination(State& s, Port* port) {
    Destination f(s, 0x102eca90, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Assignment a{f.keep(31, c.r(3))};
    f.spill(30);
    f.load(30, -0x5078);
    f.spill(29);
    f.load(29, -0x7ba8);
    f.spill(28);
    const Word staff = f.load(28, -0x7be0);
    f.push(0x70);
    if (!f.assigned(a, staff, 0x102ecaf4)) {
        f.alert(0x232, 0x102ecb34, 0x40, 0x38, 30, 29);
        f.reject(f.load(4, -0x7bac));
    } else {
        c.put32(a.club(), f.keep(0, -1));
        if (f.present(f.keep(3, c.u32(a.history())))) f.dropBook(a, 0x102ecb94);
        c.set({{4, Word(-1)}, {0, 0}});
        c.put32(a.nation(), -1);
        c.set(3, 1);
        c.put8(a.region(), -1);
        c.put32(a.competition(), -1);
        c.put8(a.regional(), 0);
        c.put8(a.special(), 0);
        c.put32(a.base + 0x1a4, -1);
    }
    f.restore<28>(0x70);
}

inline void destination(State& s, Port* port) {
    Destination f(s, 0x102ecbe0, port);
    auto& c = f.c;
    f.save<22>();
    const Word staff = f.load(22, -0x7be0);
    const Assignment a{f.keep(23, c.r(3))};
    f.load(30, -0x7ba8);
    c.set(24, c.r(4));
    f.load(31, -0x5078);
    for (unsigned i = 5; i <= 9; ++i) c.set(i + 20, c.r(i));
    f.push(0x90);
    if (!f.assigned(a, staff, 0x102ecc50)) {
        f.alert(0x263, 0x102ecc90);
        f.reject(f.load(4, -0x7bac));
    } else if (f.selected(a)) f.publish(a);
    else c.set(3, 0);
    f.finish<22>(0x90, c.r(3));
}

struct Coverage : Destination {
    using Destination::Destination;

    bool matches(Assignment a, Word nation) {
        if (specified(a.club())) {
            const Word cell = load(3, -0x7be8);
            const Word offset = keep(0, c.r(0) * 584);
            const Word club = keep(3, c.u32(cell) + offset);
            const Word country = keep(0, c.u32(club + 44));
            c.compare_logical(0, country, nation);
            if (country == nation) return true;
        }
        if (specified(a.nation(), 3)) {
            const Word id = keep(0, c.u32(nation + 104));
            c.compare(0, Int(id), Int(c.r(3)));
            if (id == c.r(3)) return true;
        }
        const Word region = keep(4, c.u8(a.region()));
        const Int area = keep(3, std::int8_t(region));
        c.compare(0, area, -1);
        if (area >= 0) {
            const Int current = keep(0, c.i8(nation + 280));
            c.compare(0, current, area);
            if (current == area) return true;
        }
        if (!flag(c.u8(a.regional()))) return false;
        const Int current = keep(3, c.i8(nation + 280));
        c.set(0, area);
        c.compare(0, current, area);
        return current == area;
    }
    bool local(Word person, Word club, Word nation) {
        const Word home = keep(3, c.u32(club + 44));
        const auto category = [&](Word country) {
            const Word type = keep(0, c.u8(country + 285));
            c.compare(0, type, 2);
            return type == 2;
        };
        if (category(home) && category(nation)) return true;
        const Word first = keep(3, c.u8(home + 280));
        const Word second = keep(0, c.u8(nation + 280));
        const Int a = keep(3, std::int8_t(first)), b = keep(0, std::int8_t(second));
        c.compare(0, a, b);
        if (a == b) return true;
        if (!flag(invoke<0x100cab10>(0x102f74f8, {person, nation, 1}))) return true;
        const Word cell = load(3, -0x7b1c);
        c.set({{4, nation}, {5, club}});
        return flag(invoke<0x10311f30>(0x102f751c, {c.u32(cell)}));
    }
};

inline void coversNation(State& s, Port* port) {
    Coverage f(s, 0x102f7330, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word nation = f.keep(31, c.r(4));
    f.spill(30);
    const Assignment a{f.keep(30, c.r(3))};
    f.spill(29);
    const Word staff = f.load(29, -0x7be0);
    f.spill(28);
    f.push(0x50);
    const Word person = f.resolve(a, staff, 0x102f7384, 29);
    const Word scope = f.keep(0, c.u8(a.scope()));
    c.compare(0, scope, 4);
    if (scope != 4 || !f.present(person) || !f.present(nation)) return f.restore<28>(0x50, 0);
    const Word club = f.keep(28, c.u32(person + 36));
    if (!f.present(club)) return f.restore<28>(0x50, 0);
    // The output fields deliberately alias their own assignment.
    const Word active = f.invoke<0x102ecbe0>(0x102f73fc,
        {a.base, a.club(), a.nation(), a.region(), a.competition(), a.regional(), a.special()});
    f.restore<28>(0x50, f.flag(active) ? f.matches(a, nation) : f.local(person, club, nation));
}
} // namespace cm::aot::player_search

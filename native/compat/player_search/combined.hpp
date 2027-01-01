#pragma once
#include "insertion.hpp"

namespace cm::aot::player_search {
// Build the baseline list before merging the ten other assignment
// slots. A contract lookup also publishes the current contract globally.
struct Combined : Insertion {
    using Insertion::Insertion;
    Assignment list() const { return {c.r(15)}; }
    Word scout() const { return c.r(21); }
    Word club() const { return c.r(19); }
    Word person() const { return c.r(20); }
    Word staff() const { return c.r(28); }
    Word running() const { return c.r(29); }

    Word homeNation() {
        const Word team = keep(3, c.u32(scout() + 36));
        present(team);
        c.set(19, team);
        if (team) {
            const Word nation = keep(0, c.u32(team + 44));
            if (present(nation)) return keep(18, nation);
        }
        const Word second = keep(3, c.u32(scout() + 32));
        return keep(18, c.u32(second ? second + 44 : scout() + 12));
    }

    Word employer(Word back, unsigned reg) {
        const Word contract = invoke<0x10082f20>(back);
        present(contract);
        c.put32(c.r(25), contract);
        if (!contract) return keep(reg, 0);
        const Word id = keep(0, c.u32(contract + 4));
        const Word clubs = keep(3, c.u32(c.r(26)));
        return keep(reg, clubs + keep(0, id * 584));
    }
    bool excluded(Word team) {
        if (!present(club())) return false;
        c.compare_logical(0, team, club());
        return team == club();
    }

    Word country(Word team) {
        if (present(team)) {
            const Word nation = keep(0, c.u32(team + 44));
            if (present(nation)) return keep(3, nation);
        }
        const Word second = keep(3, c.u32(person() + 32));
        if (present(second)) {
            const Word role = keep(0, c.u8(person() + 96));
            c.compare(0, role, 11);
            if (role != 11) return keep(3, c.u32(second + 44));
        }
        return keep(3, c.u32(person() + 12));
    }

    bool consider(Word team) {
        const Word mode = keep(0, c.u8(list().scope()));
        c.set(16, 0);
        c.compare(0, mode, 3);
        if (mode == 3) {
            if (!present(keep(0, c.u32(person() + 28)))) return false;
            c.set(16, 1);
            return true;
        }
        if (!present(keep(0, c.u32(person() + 20)))) return false;
        const Int rating = keep(0, std::int16_t(invoke<0x100cdef0>(0x102ed918, {person(), scout(), 0})));
        c.compare(0, rating, 4000);
        if (rating >= 4000 || flag(invoke<0x10311a10>(0x102ed938, {c.u32(c.r(13)), person(), club(), 0}))) {
            c.set(16, 1);
        } else {
            const Word nation = country(team);
            if (!present(nation)) return false;
            const Word region = keep(3, c.u8(nation + 280));
            const Word home = keep(0, c.u8(c.r(18) + 280));
            const Int a = keep(3, std::int8_t(region)), b = keep(0, std::int8_t(home));
            c.compare(0, a, b);
            if (a != b) return false;
            invoke<0x10082f20>(0x102ed9b4, {c.u32(c.r(24)), person()});
            if (flag(invoke<0x100d3150>(0x102ed9c0, {person(), 0})) ||
                flag(invoke<0x100d3230>(0x102ed9d4, {person(), 0}))) c.set(16, 1);
        }
        if (!flag(c.r(16))) {
            const Word cell = load(3, -0x7a64);
            c.set({{4, person()}, {5, scout()}});
            if (flag(invoke<0x102aee30>(0x102ed9fc, {c.u32(cell)}))) c.set(16, 1);
        }
        // The membership check also runs for an in-region player
        // whose remaining tests all returned false.
        return true;
    }

    bool duplicate() {
        const Result key{c.sp() + 216};
        invoke<0x10715880>(0x102eda24, {key.birth()});
        invoke<0x10715880>(0x102eda2c, {key.checked()});
        if (!present(person())) {
            alert(0x339, 0x102eda4c, 0x58);
            c.put8(running(), keep(0, 0));
            return false;
        }
        const Word count = keep(0, c.u32(list().count()));
        c.compare(0, Int(count), 0);
        if (!count) return false;
        invoke<0x1030d6e0>(0x102edaa0, {person(), key.base});
        c.set(4, c.u32(list().results()));
        c.set(7, c.r(14));
        c.set(5, c.u32(list().count()));
        const Result row{invoke<0x10775600>(0x102edab8, {key.base, c.r(4), c.r(5), Result::size})};
        if (!present(row.base)) return false;
        const Word hidden = keep(0, c.u8(row.flags()) & 1);
        record(hidden);
        return !hidden;
    }

    void include(Result row) {
        invoke<0x1030d6e0>(0x102edaf4, {person(), row.base});
        const Word today = c.r(27);
        const Word leap = keep(0, c.u8(today + 4));
        c.set(3, 0);
        const Word year = keep(5, c.u16(today + 2));
        const Word day = keep(4, c.i16(today));
        c.put16(row.checked() + 2, year);
        c.put16(row.checked(), day);
        c.put8(row.checked() + 4, leap);
        c.put8(row.flags(), 0);
        Word rating = 0;
        if (present(keep(0, c.u32(person() + 28))))
            rating = keep(0, std::int16_t(invoke<0x100cdef0>(0x102edb30, {person(), scout(), 1})));
        c.put32(row.base + 36, rating);
        c.set(0, 0);
        const Word notes = load(3, -0x7440);
        c.put32(row.base + 40, 0);
        c.set(5, person());
        const Word table = keep(4, c.u32(staff()));
        c.put8(row.base + 44, 0);
        c.set(3, c.u32(notes));
        c.put8(row.base + 45, 0);
        c.set(4, table + keep(0, c.u32(list().scout()) * 112));
        note(row, 0x102edb70);
        if (!reserve(list(), 0x102edbb4)) {
            alert(0x46b, 0x102edbdc, 0x78, 0x40);
            failed(running(), 0x102edc1c);
        }
        append(list(), row);
    }

    void candidates(Result row) {
        invoke<0x102efc10>(0x102ed894, {list().base, 0});
        c.set({{17, 0}, {22, 0}});
        for (Word i = 0; ; ++i) {
            const Word limit = load(3, -0x7be4);
            const Int n = keep(0, c.u32(limit));
            c.compare(0, Int(i), n);
            if (Int(i) >= n) return;
            const Word base = keep(0, c.u32(staff()));
            c.set(3, c.u32(c.r(24)));
            c.set(4, keep(20, base + c.r(22)));
            const Word team = employer(0x102ed8b8, 23);
            if (!excluded(team) && consider(team) && !flag(duplicate()) && flag(c.r(16))) include(row);
            c.set({{22, c.r(22) + 112}, {17, i + 1}});
        }
    }

    void merge(Assignment source) {
        const Int type = keep(0, c.i8(source.scope()));
        c.compare(0, type, 2);
        if (type == 2) return;
        c.compare(0, type, 3);
        if (type == 3) return;
        c.set({{20, 0}, {17, 0}});
        for (Word i = 0, offset = 0; ; ++i, offset += Result::size) {
            const Int n = keep(0, c.i32(source.count()));
            c.compare(0, Int(i), n);
            if (Int(i) >= n) return;
            const Word rows = keep(3, c.u32(source.results()));
            const Word at = keep(0, offset + 12);
            const Word table = keep(4, c.u32(staff()));
            const Word id = keep(0, c.u32(rows + at));
            c.set(3, c.u32(c.r(24)));
            c.set(4, table + keep(0, id * 112));
            if (!excluded(employer(0x102edd64, 0))) {
                const Word current = keep(0, c.u32(source.results()));
                invoke<0x102ed440>(0x102edda8, {list().base, current + offset});
            }
            c.set({{17, offset + Result::size}, {20, i + 1}});
        }
    }

    void combine() {
        c.set(3, c.u32(list().results()));
        c.set(6, c.r(14));
        c.set(4, c.u32(list().count()));
        c.set(5, Result::size);
        invoke<0x10768300>(0x102edcec);
        const Word directory = keep(13, invoke<0x1030f150>(0x102edcf8, {c.u32(c.r(13)), scout()}));
        c.set(18, 0);
        for (Word i = 0; i < 10; ++i) {
            // The -1 selector used elsewhere cannot occur here.
            c.compare(0, keep(0, i), -1);
            const Word offset = keep(3, i * 688);
            merge(Assignment{keep(16, directory + offset + 4)});
            c.compare(0, keep(18, i + 1), 10);
        }
        const Word count = keep(4, c.u32(list().count()));
        c.compare(0, Int(count), 0);
        if (count) invoke<0x10768300>(0x102edde4, {c.u32(list().results()), count, Result::size, c.r(14)});
    }
};

inline void combineAssignments(State& s, Port* port) {
    Combined f(s, 0x102ed730, port);
    auto& c = f.c;
    f.save<13>();
    f.load(13, -0x7b1c);
    c.set(15, c.r(3));
    f.load(24, -0x7b7c);
    f.load(25, -0x7b78);
    f.load(26, -0x7be8);
    f.load(14, -0x5080);
    f.load(27, -0x7b80);
    f.load(28, -0x7be0);
    f.load(29, -0x7bac);
    f.load(30, -0x7ba8);
    f.load(31, -0x5078);
    f.push(0x190);
    const Result row{c.sp() + 264};
    f.invoke<0x10715880>(0x102ed778, {f.keep(0, row.birth())});
    f.invoke<0x10715880>(0x102ed780, {row.checked()});
    const Word id = f.keep(0, c.u32(f.list().scout()));
    const Word table = f.keep(3, c.u32(f.staff()));
    const Word scout = f.keep(21, table + f.keep(0, id * 112));
    f.record(scout);
    if (!scout || !f.present(f.homeNation())) {
        if (!scout) f.alert(0x3e6, 0x102ed7ac, 0xb8, 0x50);
        else f.alert(0x3f8, 0x102ed848, 0x98, 0x48);
        f.reject(f.running());
        return f.finish<13>(0x190, 0);
    }
    f.candidates(row);
    f.combine();
    f.finish<13>(0x190, 1);
}
} // namespace cm::aot::player_search

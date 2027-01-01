#pragma once
#include "scan.hpp"
#include "engine/random/draw.hpp"

namespace cm::aot::player_search {
struct Trim : Scan {
    using Scan::Scan;

    bool area(Word home, Word team, Int age, Result row) {
        const auto a = list();
        const Int nation = keep(5, c.i32(a.nation()));
        c.set(21, 0);
        if (above(nation, -1) && present(home)) {
            const Int id = keep(0, c.i32(home + 104));
            c.compare(0, id, nation);
            if (id == nation) return true;
        }
        const Word raw = keep(0, c.u8(a.region()));
        const Int region = keep(5, std::int8_t(raw));
        if (above(region, -1) && present(home)) {
            const Int id = keep(0, c.i8(home + 280));
            c.compare(0, id, region);
            if (id == region) return true;
        }
        if (!flag(c.u8(a.regional())) || !below(age, 20)) return false;
        bool close = false;
        if (present(home)) {
            const Word country = keep(5, c.u32(club() + 44));
            const Word from = keep(6, c.u8(home + 280));
            const Word to = keep(0, c.u8(country + 280));
            const Int a = keep(5, std::int8_t(from));
            const Int b = keep(0, std::int8_t(to));
            c.compare(0, a, b);
            close = a == b;
        }
        if (!close) {
            c.set(5, 65536);
            const Int score = keep(4, c.i32(row.base + 40));
            if (!above(score, keep(0, 33333))) return false;
        }
        return !present(team) || interested(c.r(18), 0x102eef5c, true);
    }

    bool keepRow() {
        const auto a = list();
        const Word offset = keep(16, c.r(17) * Result::size);
        const Word base = keep(0, c.u32(a.results()));
        const Word staff = load(3, -0x7be0);
        const Result row{keep(4, base + offset)};
        const Word people = keep(3, c.u32(staff));
        const Word index = keep(0, c.u32(row.person()) * 112);
        const Word candidate = keep(18, people + index);
        const Word team = keep(3, c.u32(candidate + 36));
        const Word years = keep(0, c.i16(candidate + 92));
        const bool employed = present(team);
        const Int age = keep(6, std::int8_t(years));
        const Word home = keep(20, employed && present(keep(0, c.u32(team + 44))) ? c.r(0) : c.u32(candidate + 12));
        const bool selected = keep(21, area(home, team, age, row));
        if (flag(selected)) {
            const Word nation = keep(0, c.u32(club() + 44));
            c.compare_logical(0, home, nation);
            if (home == nation) {
                const Int known = keep(0, std::int16_t(invoke<0x100cdef0>(0x102eef94, {candidate, scout(), 0})));
                if (!below(known, 4000)) c.set(21, 0);
            }
        }
        if (present(opponent())) c.set(21, 1);
        return flag(c.r(21));
    }
    void remove(Word index, bool filtering) {
        const auto a = list();
        const Word n = keep(3, c.u32(a.count()));
        if (filtering) c.set(17, index - 1);
        else c.set(0, index * Result::size);
        const Word table = keep(filtering ? 4 : 5, c.u32(a.results()));
        const Word last = keep(filtering ? 0 : 3, (n - 1) * Result::size);
        const Result dest{keep(filtering ? 3 : 4, table + (filtering ? c.r(16) : index * Result::size))};
        const Word source = keep(filtering ? 4 : 3, table + last);
        dest.replace(*this, source);
        const Word live = keep(3, c.u32(a.count()));
        c.put32(a.count(), keep(0, live - 1));
    }

    void byDestination() {
        for (c.set(17, 0);;) {
            const Int size = keep(0, c.i32(list().count()));
            if (!below(c.r(17), size)) return;
            if (!keepRow()) remove(c.r(17), true);
            c.set(17, c.r(17) + 1);
        }
    }

    void wideDraw(Int limit) {
        // The second draw uses the result count, which can exceed 65535.
        c.set({{4, exponent}, {0, biased(limit)}});
        c.put32(at(300), c.r(0));
        c.set(5, 0x80010000);
        const Word cursor = keep(7, c.u32(c.r(31)));
        c.set(3, 65536);
        c.put32(at(296), exponent);
        c.set(6, 0x80008001);
        c.set_f(2, factor(8));
        const Word product = keep(0, Word(limit) * 10);
        c.set_f(1, c.f64(at(296)));
        c.set(5, 65535);
        c.set_f(0, factor(0));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        const Word upper = keep(3, high(c.r(6), product));
        const Word sample = keep(8, c.u16(cursor));
        const Word salt = keep(7, c.u32(c.r(30)));
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        c.put32(at(304), exponent);
        const Word sum = keep(7, sample + salt);
        const Word remainder = engine::random::residue(sum);
        carry(product + upper, 15);
        c.set({{4, sum - remainder}, {3, Word(engine::random::correction_limit(limit))}, {0, biased(remainder)}});
        c.put32(at(308), c.r(0));
        c.set_f(0, c.f64(at(304)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        c.set_f(0, fp.fmul(c.f(1), c.f(0)));
        c.put64(at(312), fp.fctiwz(0, c.f(0)));
        const Word base = keep(17, c.u32(at(316)));
        const Word extra = invoke<0x102ec510>(0x102ef300);
        const Word rounded = extra + 5;
        carry(high(0x66666667, rounded), 2);
        const Word increment = Int(rounded) / 10;
        const Int last = keep(0, Word(limit) - 1);
        c.set({{4, rounded >> 31}, {3, increment}});
        const Int result = keep(17, base + increment);
        if (above(result, last)) c.set(17, last);
    }
    void draw(bool initial) {
        const Int limit = c.r(16);
        if (!initial) c.compare(0, limit, 0);
        if (!limit) {
            c.set(17, 0);
            return;
        }
        nextSample(initial ? 0x102ef0d4 : 0x102ef238);
        c.set({{3, 65536}, {0, 65535}});
        const bool large = above(limit, 65535);
        if (!large) {
            c.set({{3, Word(-65536)}, {0, Word(-65535)}});
            c.compare(0, limit, -65535);
        }
        if (!initial && engine::random::scaled(limit)) return wideDraw(limit);
        const Word cursor = keep(3, c.u32(c.r(31)));
        c.compare(0, limit, 0);
        const Word salt = keep(0, c.u32(c.r(30)));
        const Word sum = keep(3, c.u16(cursor) + salt);
        const Word value = engine::random::bounded(sum, limit);
        c.set({{0, limit > 0 ? value : 0u - value}, {17, value}});
    }
    void reduce() {
        const Word role = keep(4, c.u32(scout() + 28));
        c.set(3, 0x55550000);
        const Word quality = keep(0, c.u8(scout() + 103));
        c.set(5, 0x55555556);
        const Int ability = keep(3, c.i16(role + 36));
        const Word first = keep(0, Word(std::int8_t(quality)) * 2);
        c.set({{4, high(0x55555556, ability)}, {3, Word(ability / 3)}});
        const Word base = first + Word(ability / 3);
        c.s.wr<1>(guest::reg::xer_ca, base + 20 < base);
        record(keep(16, base + 20));
        draw(true);
        const Int target = keep(18, c.r(17) + 50);
        for (;;) {
            const Int n = keep(16, c.i32(list().count()));
            if (!above(n, target)) return;
            draw(false);
            remove(c.r(17), false);
        }
    }

    void sort() {
        const auto a = list();
        const Int n = keep(4, c.i32(a.count()));
        c.compare(0, n, 0);
        if (!n) return;
        c.set(3, c.u32(a.results()));
        c.set(5, Result::size);
        load(6, -0x5084);
        invoke<0x10768300>(0x102eee1c);
        c.set(3, c.u32(a.results()));
        c.set(5, Result::size);
        c.set(4, c.u32(a.count()));
        load(6, -0x5088);
        invoke<0x10768300>(0x102eee30);
        byDestination();
        reduce();
        c.compare(0, Int(c.r(16)), 0);
        if (c.r(16)) {
            c.set(3, c.u32(a.results()));
            c.set(4, c.r(16));
            load(6, -0x5080);
            c.set(5, Result::size);
            invoke<0x10768300>(0x102ef438);
        } else {
            invoke<0x10775170>(0x102ef444, {c.u32(a.results())});
            c.put32(a.results(), keep(0, 0));
            c.put32(a.capacity(), 0);
        }
    }
    bool run() {
        const auto row = candidate();
        invoke<0x10715880>(0x102ede34, {keep(0, row.birth())});
        invoke<0x10715880>(0x102ede3c, {row.checked()});
        if (!present(resolveScout(0x102ede70, 28, true))) return abortSearch(0x4b7, 0x102edeb4, 216, 128);
        if (!present(keep(24, c.u32(scout() + 36)))) return abortSearch(0x4c1, 0x102edf24, 184, 120);
        setBenchmark(18, invoke<0x102fd640>(0x102edf80, {club(), 0, 0}));
        const auto a = list();
        invoke<0x102efc10>(0x102edfb4, {a.base, 0});
        c.set({{3, 0x80000000}, {0, 0x7fffffff}});
        for (Word i = 0; i < 10; ++i) c.put32(a.base + 460 + i * 4, 0x7fffffff);
        if (flag(c.u8(a.special())) && !nextOpponent()) return false;
        collect();
        sort();
        return true;
    }
};

inline void gather(State& s, Port* port) {
    Trim f(s, 0x102ede00, port);
    auto& c = f.c;
    f.save<13>();
    f.load(29, -0x507c);
    c.set(15, c.r(3));
    f.load(30, -0x7b90);
    f.load(14, -0x7b8c);
    f.load(13, -0x7b88);
    f.load(31, -0x7b84);
    f.push(0x1a0);
    f.finish<13>(0x1a0, f.run());
}
} // namespace cm::aot::player_search

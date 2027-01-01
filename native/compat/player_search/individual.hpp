#pragma once
#include "ratings.hpp"

namespace cm::aot::player_search {
struct Individual : Ratings<true> {
    using Ratings::Ratings;
    Word person() const { return c.r(16); }
    Word output() const { return c.r(17); }
    Word mode() const { return c.r(18); }
    Word fixture() const { return c.r(19); }
    Word player() const { return c.r(27); }
    Result candidate() const { return {at(284)}; }
    Word employer() const { return at(584); }

    void enter() {
        save<32>();
        c.put_f64(c.sp() - 8, c.f(31));
        transfer<13, false>(16);
        c.set(15, c.r(3));
        load(29, -0x507c);
        c.set(16, c.r(4));
        load(30, -0x7b90);
        c.set(17, c.r(5));
        load(14, -0x7b8c);
        c.set(18, c.r(7));
        load(13, -0x7b88);
        c.set(19, c.r(8));
        load(31, -0x7b84);
        c.set(20, c.r(9));
        push(0x2b0);
        c.set(0, candidate().birth());
        c.put32(at(724), c.r(6));
        c.set(3, c.r(0));
        c.put8(at(743), c.r(10));
        invoke<0x10715880>(0x102f58e4);
        invoke<0x10715880>(0x102f58ec, {candidate().checked()});
        invoke<0x10715880>(0x102f58f4, {at(196)});
        invoke<0x10715880>(0x102f58fc, {at(248)});
        invoke<0x10715880>(0x102f5904, {at(232)});
    }
    void leave() {
        c.set(0, c.u32(at(0x2b8)));
        c.set(1, at(0x2b0));
        c.set_f(31, c.f64(c.sp() - 8));
        c.set_lr(c.r(0));
        transfer<13, true>(16);
        c.finish();
    }
    Word lookup(Word back) {
        const Word contracts = load(3, -0x7b7c);
        c.set(4, person());
        return invoke<0x10082f20>(back, {c.u32(contracts)});
    }
    bool prepare() {
        // Unlike the bulk scan this path reads the club immediately,
        // including after a failed stored identity check.
        resolveScout(0x102f5934);
        if (!present(keep(24, c.u32(scout() + 36)))) {
            report(0xfeb, 0x102f597c, 148, 108);
            const Word running = load(3, -0x7bac);
            c.put8(running, keep(0, 0));
            return false;
        }
        const Word id = keep(0, c.u32(list().scout()));
        const bool record = present(output());
        const Word cell = load(3, -0x7be0);
        const Word offset = keep(0, id * 112);
        const Word owner = keep(21, keep(3, c.u32(cell)) + offset);
        if (record) c.put8(output() + 102, keep(0, -1));
        setBenchmark(23, invoke<0x102fd640>(0x102f59f8, {club(), 0, 0}));
        const Word contract = lookup(0x102f5a30);
        const Word active = load(4, -0x7b78);
        const bool employed = present(contract);
        c.put32(active, contract);
        if (employed) {
            const Word id = keep(0, c.u32(contract + 4));
            const Word clubs = load(3, -0x7be8);
            const Word offset = keep(0, id * 584);
            c.set(0, keep(3, c.u32(clubs)) + offset);
        } else c.set(0, 0);
        c.set(27, c.u32(person() + 20));
        c.put32(employer(), c.r(0));
        if (!present(player())) return false;

        const Word registry = load(3, -0x7b1c);
        c.set({{4, person()}, {5, club()}});
        invoke<0x10312340>(0x102f5a80, {c.u32(registry)});
        if (flag(c.u8(load(3, -0x797c)))) {
            const Word data = load(3, -0x7978);
            c.set(4, owner);
            if (present(invoke<0x106fdb00>(0x102f5aa0, {c.u32(data)})))
                invoke<0x106fec70>(0x102f5ab4, {c.r(3), person(), scout()});
        }
        if (!present(fixture())) return true;
        const Word watched = load(3, -0x7aa8);
        const Word subject = keep(4, c.u32(fixture()));
        const Word current = keep(0, c.u32(watched));
        c.compare(0, Int(subject), Int(current));
        if (subject == current) {
            const Word manager = load(3, -0x7a60);
            c.set(4, fixture());
            const Word game = invoke<0x1048ad10>(0x102f5ae0, {c.u32(manager)});
            if (present(game)) c.put8(game + 58, keep(0, 2));
        }
        return true;
    }

    void rate() {
        nextSample(0x102f5b10);
        positiveNoise(0x102f5b64, 21);
        const Word raw = evaluate(person(), player(), 0x1e80, 22, 0x102f5be4);
        const Word withNoise = keep(0, raw + c.r(21));
        const Word p = keep(4, c.u32(person() + 20));
        c.set(26, withNoise - c.r(22));
        const Word bonus = keep(0, c.u32(at(724)));
        const Word first = keep(3, c.u8(p + 61));
        c.set(26, current() + bonus);
        const Word second = keep(0, c.u8(p + 60));
        const Word third = keep(5, c.u8(p + 63));
        c.set(0, second + first);
        const Word fourth = keep(6, c.u8(p + 46));
        c.set(0, c.r(0) + third);
        const Word fifth = keep(3, c.u8(p + 68));
        c.set(0, c.r(0) + fourth);
        const Word left = keep(5, c.u8(p + 54));
        const Word total = keep(0, fifth + c.r(0));
        const Word right = keep(3, c.u8(p + 27));
        const Int five = keep(21, std::int8_t(total));
        c.set(4, std::int8_t(left));
        c.set(0, std::int8_t(right));
        const Word pair = keep(0, c.r(4) + c.r(0));
        const Int two = keep(22, std::int8_t(pair));
        strengths(26, five, two, true);
        weaknesses(26, five, two, false);
        const Word age = keep(4, c.i16(person() + 92));
        if (above(keep(0, std::int8_t(age)), 34)) scale(26, 56);
        if (!below(keep(0, std::int8_t(age)), 25)) {
            c.set(25, 0);
            return;
        }
        nextSample(0x102f5e54);
        positiveNoise(0x102f5eac, 0, 588);
        const Word youth = evaluate(person(), player(), 0x1f00, 25, 0x102f5f2c);
        const Word noise = keep(0, c.u32(at(588)));
        const bool low = below(current(), 5250);
        c.set(25, keep(0, youth + noise) - potential());
        const Word adjustment = keep(0, c.u32(at(724)));
        c.set(25, potential() + adjustment);
        if (low) scale(25, 56);
        else if (below(current(), 7000) && above(keep(0, std::int8_t(c.i16(person() + 92))), 19))
            scale(25, 64);
        weaknesses(25, five, two, true);
        strengths(25, five, two);
    }

    bool required() {
        const Int request = keep(0, std::int8_t(mode()));
        c.compare(0, request, 1);
        return request == 1;
    }
    void describe() {
        const auto row = candidate();
        invoke<0x1030d6e0>(0x102f6234, {person(), row.base});
        const Word today = load(3, -0x7b80);
        c.put8(row.flags(), keep(0, 0));
        c.set(5, person());
        const Word leap = keep(7, c.u8(today + 4));
        const Word y = keep(22, today + 2);
        const Word year = keep(4, c.u16(y));
        c.set(21, today + 4);
        const Word day = keep(3, c.i16(today));
        c.put16(row.checked() + 2, year);
        const Word manager = load(6, -0x7440);
        c.put16(row.checked(), day);
        const Word staff = load(3, -0x7be0);
        c.put8(row.checked() + 4, leap);
        const Word base = keep(4, c.u32(staff));
        c.put32(row.base + 36, current());
        c.set(3, c.u32(manager));
        c.put32(row.base + 40, potential());
        const Word offset = keep(0, c.u32(list().scout()) * 112);
        c.set(4, base + offset);
        note(row, 0x102f628c);
        grade(row);
    }
    bool starsAt(Word field, Int threshold) {
        const Int rating = keep(0, c.i8(field));
        return !below(rating, threshold);
    }
    bool rated(Int threshold) {
        return starsAt(candidate().base + 44, threshold) || starsAt(candidate().base + 45, threshold);
    }
    void update(Word found) {
        const auto priorTop = [&](Word at) {
            const Word value = keep(0, c.u8(at));
            c.compare(0, value, 5);
            return value == 5;
        };
        if (priorTop(found + 44) || priorTop(found + 45)) c.set(25, 1);
        const Word year = keep(0, c.u16(c.r(22)));
        const Word date = load(4, -0x7b80);
        c.put16(found + 26, year);
        c.put16(found + 24, keep(0, c.i16(date)));
        c.put8(found + 28, keep(0, c.u8(c.r(21))));
        const auto src = candidate().base;
        const Word flags = keep(4, c.u8(found + 32));
        c.put8(found + 32, keep(0, c.u8(src + 32) | flags));
        for (Word i : {36, 40}) c.put32(found + i, keep(0, c.u32(src + i)));
        for (Word i : {44, 45, 47}) c.put8(found + i, keep(0, c.u8(src + i)));
    }
    void remember() {
        const auto a = list();
        const auto row = candidate();
        const Int n = keep(5, c.i32(a.count()));
        c.set(25, 0);
        c.compare(0, n, 0);
        if (n) {
            c.set(4, c.u32(a.results()));
            c.set(3, row.base);
            load(7, -0x5080);
            c.set(6, Result::size);
            invoke<0x10775600>(0x102f6588);
        } else c.set(3, 0);
        if (present(c.r(3))) return update(c.r(3));
        if (!flag(c.u8(row.base + 44)) && !flag(c.u8(row.base + 45))) return;
        if (!above(keep(0, c.i32(a.nation())), -1) && !above(keep(0, c.i32(a.competition())), -1) &&
            !flag(c.u8(a.regional())) && !above(keep(0, c.i8(a.region())), -1)) return;
        if (!reserve(a, 0x102f6680)) {
            report(0x1107, 0x102f66a8, 116, 100);
            failed(load(4, -0x7bac), 0x102f66f4);
        }
        const Word index = keep(0, c.u32(a.count()));
        c.set(5, Result::size);
        const Word table = keep(4, c.u32(a.results()));
        const Word offset = keep(3, index * Result::size);
        const Word id = keep(0, c.u32(row.base));
        load(6, -0x5080);
        const Result dest{keep(3, table + offset)};
        c.put32(dest.base, id);
        dest.copyRest(*this, row.base, 0);
        const Word count = keep(3, c.u32(a.count()));
        c.put32(a.count(), keep(0, count + 1));
        c.set(3, c.u32(a.results()));
        c.set(4, c.u32(a.count()));
        invoke<0x10768300>(0x102f67ac);
    }
};
} // namespace cm::aot::player_search

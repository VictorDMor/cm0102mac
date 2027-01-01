#pragma once
#include "scout_work.hpp"
#include "engine/random/draw.hpp"

namespace cm::aot::player_search {
struct Daily : ScoutWork {
    using ScoutWork::ScoutWork;
    Word scout() const { return c.r(26); }
    Word stage() const { return list().base + 440; }
    Word opponent() const { return list().base + 420; }
    Word next() const { return list().base + 432; }
    Word scratchRows() const { return at(0x54c); }
    Word managerClub() const { return at(0x550); }
    Word lastTeam() const { return at(0x554); }
    Word stages() const { return at(0x558); }
    Word leap() const { return at(0x55c); }
    Word year() const { return at(0x560); }

    void enter() {
        save<32>();
        c.put_f64(c.sp() - 8, c.f(31));
        transfer<13, false>(16);
        c.set(15, c.r(3));
        load(23, -0x7978);
        load(22, -0x797c);
        load(21, -0x7b28);
        load(27, -0x7b7c);
        load(28, -0x7b78);
        load(29, -0x7be8);
        load(30, -0x7b84);
        push(0x5d0);
        invoke<0x10715880>(0x102f2edc, {at(184)});
    }
    void leave(bool ok) {
        c.set(3, ok);
        c.set(0, c.u32(at(0x5d8)));
        c.set(1, at(0x5d0));
        c.set_f(31, c.f64(c.sp() - 8));
        c.set_lr(c.r(0));
        transfer<13, true>(16);
        c.finish();
    }
    bool active() {
        const auto a = list();
        const Word kind = keep(0, c.u8(a.scope()));
        c.compare(0, kind, 4);
        if (kind != 4 || !present(resolveScout(0x102f2f20, 26))) return false;
        const auto set = [&](Int field) {
            c.set(0, field);
            c.compare(0, field, -1);
            return field != -1;
        };
        return set(c.i32(a.nation())) || set(c.i8(a.region())) || set(c.i32(a.competition())) ||
               flag(c.u8(a.regional())) || flag(c.u8(a.special()));
    }
    bool due() {
        const Word today = load(3, -0x7b80);
        c.set(5, 0);
        const Word date = keep(4, c.u32(next()));
        c.set(0, today + 2);
        const Word cell = load(3, -0x7be0);
        c.put32(year(), c.r(0));
        const Word id = keep(0, c.u32(list().scout()));
        c.put32(at(64), date);
        const Word base = keep(7, c.u32(cell));
        const Word offset = keep(6, id * 112);
        const Word ref = keep(3, c.u32(year()));
        const Word expected = keep(4, c.u16(at(66)));
        const Word actual = keep(0, c.u16(ref));
        const Word owner = keep(19, base + offset);
        const Word tail = keep(3, c.u32(next() + 4));
        c.compare_logical(0, expected, actual);
        const Word team = keep(0, c.u32(owner + 36));
        c.put32(at(68), tail);
        c.put32(managerClub(), team);
        if (expected == actual) {
            const Word date = load(3, -0x7b80);
            const Int d = keep(4, c.i16(at(64)));
            const Int now = keep(0, c.i16(date));
            c.compare(0, d, now);
            if (d == now) c.set(5, 1);
        }
        c.compare(0, Int(c.r(5)), 0);
        return c.r(5) != 0;
    }

    Word contractTeam(Word back, unsigned reg) {
        const Word contract = invoke<0x10082f20>(back);
        const bool exists = present(contract);
        c.put32(c.r(28), contract);
        if (!exists) return keep(reg, 0);
        const Word id = keep(0, c.u32(contract + 4));
        const Word table = keep(3, c.u32(c.r(29)));
        return keep(reg, table + keep(0, id * 584));
    }
    bool local(Word who, Word club, Word employer, Word nation, Result row) {
        const auto a = list();
        const Int country = keep(6, c.i32(a.nation()));
        if (above(country, -1) && present(nation)) {
            const Int id = keep(0, c.i32(nation + 104));
            c.compare(0, id, country);
            if (id != country) return false;
        }
        const Word raw = keep(0, c.u8(a.region()));
        const Int region = keep(6, std::int8_t(raw));
        if (above(region, -1) && present(nation)) {
            const Int id = keep(0, c.i8(nation + 280));
            c.compare(0, id, region);
            if (id != region) return false;
        }
        if (!flag(c.u8(a.regional()))) return true;
        if (!below(keep(0, std::int8_t(c.i16(who + 92))), 20)) return false;
        bool same = false;
        if (present(nation)) {
            const Word home = keep(6, c.u32(club + 44));
            const Word first = keep(7, c.u8(nation + 280));
            const Word second = keep(0, c.u8(home + 280));
            const Int x = keep(6, std::int8_t(first));
            const Int y = keep(0, std::int8_t(second));
            c.compare(0, x, y);
            same = x == y;
        }
        if (!same) {
            c.set(6, 65536);
            const Int score = keep(7, c.i32(row.base + 40));
            if (!above(score, keep(0, 40000))) return false;
        }
        return !present(employer);
    }
    bool valid(Word who, Result row) {
        const Word employer = keep(3, c.u32(who + 36));
        const Word nation = keep(5, present(employer) && present(keep(0, c.u32(employer + 44))) ?
                                          c.r(0) : c.u32(who + 12));
        const Word club = keep(4, c.u32(scout() + 36));
        c.set(20, 1);
        if (!present(club) || !present(keep(0, c.u32(who + 20)))) return false;
        if (flag(c.u8(list().special()))) return true;
        if (!local(who, club, employer, nation, row)) return false;
        const Word home = keep(0, c.u32(club + 44));
        c.compare_logical(0, nation, home);
        if (nation == home) {
            const Int known = keep(0, std::int16_t(invoke<0x100cdef0>(0x102f32c8, {who, scout(), 0})));
            if (!below(known, 4000)) return false;
        }
        c.set(3, c.u32(c.r(27)));
        c.set(4, who);
        const Word actual = contractTeam(0x102f32e8, 3);
        const Word team = keep(0, c.u32(scout() + 36));
        c.compare_logical(0, actual, team);
        if (actual == team) return false;
        return !flag(invoke<0x102de3c0>(0x102f332c, {c.u32(c.r(21)), who}));
    }
    bool pending(Result row) {
        const Word bit = keep(0, c.u8(row.flags()) & 1);
        record(bit);
        return bit != 0;
    }
    void consider() {
        const auto a = list();
        const Word step = keep(13, c.r(17) * Result::size);
        const Word base = keep(4, c.u32(a.results()));
        const Word visible = keep(0, c.u8(c.r(22)));
        const Word cell = load(3, -0x7be0);
        const Result row{keep(18, base + step)};
        const bool reveal = flag(visible);
        const Word id = keep(0, c.u32(row.person()));
        const Word people = keep(3, c.u32(cell));
        const Word person = keep(14, people + keep(0, id * 112));
        if (reveal) {
            const Word record = invoke<0x106fdb00>(0x102f3178, {c.u32(c.r(23)), c.r(19)});
            if (present(record)) invoke<0x106fec70>(0x102f318c, {record, person, scout()});
        }
        if (flag(keep(20, valid(person, row)))) {
            if (pending(row)) c.set(16, c.r(16) + 1);
        } else {
            const Word n = keep(3, c.u32(a.count()));
            c.set(17, c.r(17) - 1);
            const Word data = keep(4, c.u32(a.results()));
            const Word last = keep(0, (n - 1) * Result::size);
            const Result to{keep(3, data + step)};
            to.replace(*this, keep(4, data + last));
            const Word live = keep(3, c.u32(a.count()));
            c.put32(a.count(), keep(0, live - 1));
        }
        c.set(17, c.r(17) + 1);
    }
    void filter() {
        const auto a = list();
        const bool single = above(keep(0, c.i32(a.competition())), -1) || flag(c.u8(a.special()));
        c.put32(stages(), keep(0, single ? 1 : 8));
        c.set({{3, a.base}, {16, 0}, {4, 0}});
        invoke<0x102efcb0>(0x102f312c);
        const Int n = keep(0, c.i32(a.count()));
        c.compare(0, n, 0);
        if (!n) return;
        c.set(17, 0);
        while (below(c.r(17), keep(4, c.i32(a.count())))) consider();
        c.compare(0, Int(c.r(4)), 0);
        if (c.r(4)) {
            c.set(3, c.u32(a.results()));
            c.set(5, Result::size);
            load(6, -0x5080);
            invoke<0x10768300>(0x102f342c);
        } else {
            invoke<0x10775170>(0x102f3438, {c.u32(a.results())});
            c.put32(a.results(), keep(0, 0));
            c.put32(a.capacity(), 0);
        }
    }

    void advancePool(Word back) {
        const Word cell = load(3, -0x7b88);
        const Word current = keep(4, c.u32(c.r(30)));
        const Word end = keep(0, c.u32(cell));
        const Word next = keep(3, current + 2);
        c.compare_logical(0, next, end);
        c.put32(c.r(30), next);
        if (next > end) {
            c.put32(c.r(30), load(0, -0x7b8c));
            const Word salt = keep(0, invoke<0x1077b770>(back) & 65535);
            c.put32(load(3, -0x7b90), salt);
        }
    }

    void quota() {
        const auto a = list();
        const Int round = keep(3, c.i8(stage()));
        const Int total = keep(0, c.i32(stages()));
        if (below(round, total)) {
            advancePool(0x102f3480);
            const Word salt = load(3, -0x7b90);
            c.set(4, 0x51ec0000);
            const Word cursor = keep(6, c.u32(c.r(30)));
            const Word bias = keep(5, c.u32(salt));
            c.set(3, 0x51eb851f);
            const Word roll = keep(4, c.u16(cursor));
            const Word stagesLeft = keep(0, c.u32(stages()));
            const Word draw = keep(5, roll + bias);
            const Word count = keep(6, c.u32(a.count()));
            const Word product = high(0x51eb851f, draw);
            carry(product, 4);
            c.set(4, product >> 31);
            const Word weight = Int(draw) % 50 + 75;
            c.set(3, count * weight);
            c.set(0, stagesLeft * 100);
            if (!c.r(0)) [[unlikely]] c.s.pc = 0x102f34d4;
            c.set(3, divide_signed<4>(c.r(3), c.r(0)));
        } else c.set(3, c.r(16));
        const Int requested = c.r(3);
        const Int bounded = keep(0, above(requested, 1) ? requested : 1);
        if (below(bounded, c.r(16))) c.set(21, above(requested, 1) ? requested : 1);
        else c.set(21, c.r(16));
        const Word today = load(3, -0x7b80);
        const Word count = keep(4, c.u32(a.count()));
        c.put32(leap(), keep(0, today + 4));
        c.set(16, count - c.r(16));
    }

    void wideIndex(Int limit) {
        c.set({{5, exponent}, {0, biased(limit)}, {3, 0x80010000}});
        c.put32(at(0x548), c.r(0));
        c.set(7, 0x80008001);
        const Word constants = load(3, -0x507c);
        c.put32(at(0x544), exponent);
        c.set(4, 65536);
        c.set_f(2, c.f64(constants + 8));
        const Word tenfold = keep(0, Word(limit) * 10);
        c.set_f(1, c.f64(at(0x544)));
        c.set(6, 65535);
        c.set_f(0, c.f64(constants));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        const Word cursor = keep(8, c.u32(c.r(30)));
        const Word salt = load(3, -0x7b90);
        const Word upper = keep(4, high(0x80008001, tenfold));
        const Word sample = keep(8, c.u16(cursor));
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        const Word bias = keep(3, c.u32(salt));
        c.put32(at(0x53c), exponent);
        const Word sum = keep(5, sample + bias);
        const Word remainder = engine::random::residue(sum);
        carry(tenfold + upper, 15);
        c.set({{4, sum - remainder}, {3, Word(engine::random::correction_limit(limit))}, {0, biased(remainder)}});
        c.put32(at(0x540), c.r(0));
        c.set_f(0, c.f64(at(0x53c)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        c.set_f(0, fp.fmul(c.f(1), c.f(0)));
        c.put64(at(0x534), fp.fctiwz(0, c.f(0)));
        const Word base = keep(14, c.u32(at(0x538)));
        const Word extra = invoke<0x102ec510>(0x102f3638);
        const Word rounded = extra + 5;
        carry(high(0x66666667, rounded), 2);
        const Word increment = Int(rounded) / 10;
        const Int last = keep(0, Word(limit) - 1);
        c.set({{4, rounded >> 31}, {3, increment}});
        const Int result = keep(14, base + increment);
        if (above(result, last)) c.set(14, last);
    }
    void pick() {
        const Int size = keep(13, c.i32(list().count()));
        c.compare(0, size, 0);
        if (!size) {
            c.set(14, 0);
            return;
        }
        advancePool(0x102f3564);
        c.set({{3, 65536}, {0, 65535}});
        if (!above(size, 65535)) {
            c.set({{3, Word(-65536)}, {0, Word(-65535)}});
            c.compare(0, size, -65535);
        }
        if (engine::random::scaled(size)) return wideIndex(size);
        const Word salt = load(3, -0x7b90);
        c.compare(0, size, 0);
        const Word cursor = keep(4, c.u32(c.r(30)));
        const Word bias = keep(0, c.u32(salt));
        const Word sum = keep(3, c.u16(cursor) + bias);
        const Word index = engine::random::bounded(sum, size);
        c.set({{0, size > 0 ? index : 0u - index}, {14, index}});
    }
    void reschedule() {
        const Int competition = keep(0, c.i32(list().competition()));
        const bool tournament = above(competition, -1);
        const Word date = at(tournament ? 80 : 72);
        if (tournament) invoke<0x10717890>(0x102f4fa4, {date, list().base + 452, 2});
        else {
            advancePool(0x102f4fe8);
            const Word cursor = keep(6, c.u32(c.r(30)));
            c.set(4, 0x92490000);
            const Word cell = load(3, -0x7b90);
            c.set(0, 0x92492493);
            const Word roll = keep(6, c.u16(cursor));
            const Word salt = keep(5, c.u32(cell));
            c.set(3, date);
            load(4, -0x7b80);
            const Word sum = keep(6, roll + salt);
            carry(high(0x92492493, sum) + sum, 2);
            c.set(5, keep(0, Int(sum) % 7 + 2));
            invoke<0x10717890>(0x102f5040);
        }
        c.put16(next() + 2, keep(0, c.u16(date + 2)));
        c.put16(next(), keep(0, c.i16(date)));
        c.put8(next() + 4, keep(0, c.u8(date + 4)));
        const Word round = keep(3, c.u8(stage()));
        c.put8(stage(), keep(0, round + 1));
    }
};
} // namespace cm::aot::player_search

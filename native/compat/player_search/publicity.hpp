#pragma once
#include "individual.hpp"
#include "engine/random/draw.hpp"

namespace cm::aot::player_search {
struct Publicity : Individual {
    using Individual::Individual;
    Word accounts() const { return c.r(23); }
    Word seller() const { return c.r(21); }

    bool drawStory() {
        const Word p = keep(4, c.u32(person() + 20));
        c.set(3, 0x1b4e81b5);
        const Int reputation = keep(0, c.i16(p + 10));
        const Word product = high(0x1b4e81b5, reputation);
        carry(product, 5);
        c.set(3, product >> 31);
        const Word quotient = keep(0, reputation / 300);
        c.s.wr<1>(guest::reg::xer_ca, quotient <= 37);
        const Int limit = keep(21, 37 - quotient);
        c.compare(0, limit, 0);
        if (!limit) c.set(22, 0);
        else {
            // A signed 16-bit reputation bounds this draw to [-72,146].
            nextSample(0x102f6848);
            c.set({{3, Word(-65536)}, {0, Word(-65535)}});
            c.compare(0, limit, -65535);
            const Word cursor = keep(3, c.u32(c.r(31)));
            c.compare(0, limit, 0);
            const Word salt = keep(0, c.u32(c.r(30)));
            const Word sum = keep(3, c.u16(cursor) + salt);
            const Word value = engine::random::bounded(sum, limit);
            c.set({{0, limit > 0 ? value : 0u - value}, {22, value}});
        }
        c.compare(0, Int(c.r(22)), 0);
        return !c.r(22);
    }

    bool notable() {
        nextSample(0x102f6998);
        const Word cursor = keep(4, c.u32(c.r(31)));
        c.set(3, 0x10620000);
        const Word p = keep(5, c.u32(person() + 20));
        c.set(0, divide500);
        const Word draw = keep(4, c.u16(cursor));
        const Word salt = keep(3, c.u32(c.r(30)));
        const Int reputation = keep(5, c.i16(p + 10));
        const Word sum = keep(4, draw + salt);
        carry(high(divide500, sum), 7);
        const Int offset = keep(3, Int(sum) % 2000);
        if (above(reputation, keep(0, offset + 5000))) return true;
        const Word team = keep(3, c.u32(person() + 36));
        return present(team) && flag(invoke<0x1014c2e0>(0x102f6a04, {team, 0, 1, 0, 0}));
    }

    void updateEmployer() {
        const Word cell = load(3, -0x7b7c);
        c.set({{4, person()}, {21, 0}});
        const Word contract = invoke<0x10082f20>(0x102f6a58, {c.u32(cell)});
        const Word current = load(4, -0x7b78);
        const bool exists = present(contract);
        c.put32(current, contract);
        if (exists) {
            const Word packed = (Word(c.u8(contract + 56)) << 24) & 0xfe000000;
            carry(packed, 26);
            const Int type = keep(0, Int(packed) >> 26);
            c.compare(0, type, 5);
            if (type != 5) c.set(21, 1);
        }
        c.compare(0, Int(seller()), 0);
        if (seller()) {
            const Word active = keep(4, c.u32(load(3, -0x7b78)));
            const Word clubs = load(3, -0x7be8);
            const Word id = keep(0, c.u32(active + 4));
            const Word table = keep(3, c.u32(clubs));
            c.set(21, table + keep(0, id * 584));
        }
        const Word contracts = load(3, -0x7b7c);
        c.set(4, person());
        c.put32(employer(), seller());
        const Word job = invoke<0x10082f20>(0x102f6ac4, {c.u32(contracts)});
        const Word cursor = keep(4, c.u32(c.r(31)));
        c.set(22, job);
        const Word end = keep(0, c.u32(c.r(13)));
        const Word next = keep(3, cursor + 2);
        c.compare_logical(0, next, end);
        c.put32(c.r(31), next);
        if (next > end) rollover(0x102f6ae8);
    }

    // The two offsets have different widths. The latter narrows to
    // a signed halfword after taking a remainder modulo 40000.
    void priceOffsets() {
        const Word cursor = keep(7, c.u32(c.r(31)));
        c.set(3, 0x68dc0000);
        const Word salt = keep(5, c.u32(c.r(30)));
        constexpr Word divisor = 0x68db8bad;
        c.set(4, divisor);
        const Word draw = keep(6, c.u16(cursor));
        const Word next = keep(3, cursor + 2);
        const Word end = keep(0, c.u32(c.r(13)));
        const Word sum = keep(5, salt + draw);
        c.put32(c.r(31), next);
        const Word product = keep(4, high(divisor, sum));
        c.compare_logical(0, next, end);
        carry(product, 13);
        c.set(3, product >> 31);
        c.put32(at(216), keep(0, Int(sum) % 20000));
        if (next > end) rollover(0x102f6b44);

        const Word second = keep(5, c.u32(c.r(31)));
        c.set({{4, 0x68dc0000}, {3, 65536}});
        const Word live = keep(6, c.u32(c.r(30)));
        const Word value = keep(7, c.u16(second));
        const Word total = keep(11, value + live);
        const Word upper = high(divisor, total);
        carry(upper, 14);
        c.set({{3, accounts()}, {4, person()}, {5, 1}, {6, 0}, {7, 1}, {8, 0},
               {9, Word(Int(total) / 40000)}, {10, upper >> 31}});
        c.put32(at(208), keep(0, std::int16_t(Int(total) % 40000)));
        invoke<0x100f5770>(0x102f6ba8);
    }
    bool positive(Word hi, Word lo) {
        const bool ok = Int(hi) > 0 || (!hi && lo);
        c.set({{0, 0u - lo}, {3, ok}});
        c.s.wr<1>(guest::reg::xer_ca, !ok);
        record(ok);
        return ok;
    }
    void budget() {
        c.set({{6, 0}, {5, 0x80000000}});
        bool funded = positive(c.r(3), c.r(4));
        if (funded) {
            const Word hi = keep(0, c.u32(accounts()));
            const Word lo = keep(4, c.u32(accounts() + 4));
            funded = positive(hi, lo);
        }
        if (!funded) c.put32(at(216), keep(0, -10000));
        const Word transfers = load(3, -0x7b40);
        c.set({{5, c.r(22)}, {6, club()}, {4, at(204)}});
        const Word mgr = keep(3, c.u32(transfers));
        c.set(7, at(96));
        const Word free = invoke<0x1036fbf0>(0x102f6c10, {c.u32(mgr + 2440)});
        if (!present(seller()) || flag(free)) {
            c.set(13, 0);
            return;
        }
        const bool special = flag(invoke<0x1014c2e0>(0x102f6c40, {seller(), 0, 1, 0, 0}));
        const Word contracts = load(3, -0x7b7c);
        c.set({{4, seller()}, {5, club()}, {6, person()}});
        c.set(3, c.u32(contracts));
        if (special) c.set(13, invoke<0x10089a40>(0x102f6c60));
        else c.set(13, invoke<0x10085860>(0x102f6c8c, {c.r(3), seller(), club(), person(), 0, 1, 1}));
    }
    bool enough() {
        fp.fcmp(0, c.f(1), c.f(31));
        if (c.cr(0) & 4) c.set_cr(0, c.cr(0) | 2);
        return c.cr(0) & 2;
    }
    bool affordable() {
        invoke<0x100f5770>(0x102f6cac, {accounts(), person(), 1, 0, 1, 0});
        invoke<0x10773c80>(0x102f6cb0);
        c.set({{3, biased(c.r(13))}, {0, exponent}});
        c.put32(at(564), c.r(3));
        c.set_f(2, factor(8));
        c.put32(at(560), exponent);
        c.set_f(3, factor(40));
        c.set_f(0, c.f64(at(560)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        c.set_f(31, fp.fmul(c.f(3), c.f(0)));
        if (enough()) return true;
        c.set(3, c.u32(accounts()));
        c.set(4, c.u32(accounts() + 4));
        invoke<0x10773c80>(0x102f6cec);
        return enough();
    }

    void publicity() {
        if (!above(keep(0, c.i8(candidate().base + 44)), 2) &&
            !above(keep(0, c.i8(candidate().base + 45)), 2)) return;
        const Word manager = load(3, -0x7ab8);
        c.set(4, club());
        const Word cash = keep(23, invoke<0x10103510>(0x102f67dc, {c.u32(manager)}));
        record(cash);
        if (!cash || flag(invoke<0x100c7d00>(0x102f67ec, {club()}))) return;
        if (!drawStory() || !notable() || !interested(person(), 0x102f6a34)) return;
        updateEmployer();
        priceOffsets();
        budget();
        if (!affordable()) return;

        const Word transfers = load(3, -0x7b40);
        c.set({{4, person()}, {5, club()}, {6, 1}});
        const Word control = keep(3, c.u32(transfers));
        c.set({{7, 0}, {8, 1}, {9, 0}});
        invoke<0x10369080>(0x102f6d20, {c.u32(control + 2440)});
        const Word media = load(3, -0x7b94);
        c.set({{4, person()}, {5, club()}, {6, c.r(13)}});
        invoke<0x10698bb0>(0x102f6d38, {c.u32(media)});
    }
};
} // namespace cm::aot::player_search

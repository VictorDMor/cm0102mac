#pragma once
#include "scout_work.hpp"

namespace cm::aot::player_search {
// The bulk search and an individual report share the two noisy scores,
// thresholds and stars. Their conversion scratch areas and the lifetime
// of the one-star cutoff differ.
template<bool individual> struct Ratings : ScoutWork {
    using ScoutWork::ScoutWork;
    static constexpr Word scratch = individual ? 0x238 : 0x130;
    Word club() const { return c.r(24); }
    Word scout() const { return c.r(28); }
    Word benchmark() const { return c.r(individual ? 23 : 18); }
    Word current() const { return c.r(individual ? 26 : 23); }
    Word potential() const { return c.r(individual ? 25 : 22); }
    double factor(Word offset) const { return c.f64(c.r(29) + offset); }

    void setBenchmark(unsigned reg, Word value) {
        const Int score = keep(reg, value);
        c.compare(0, score, 1750);
        if (score < 1750) c.set(reg, 1750);
        else {
            c.set({{3, 0x10000}, {0, 35000}});
            c.compare(0, score, 35000);
            if (score > 35000) c.set(reg, 35000);
        }
    }

    // These paths retain the pool in split registers. On rollover,
    // publish its base before obtaining a new salt.
    void rollover(Word back) {
        c.put32(c.r(31), c.r(14));
        const Word value = invoke<0x1077b770>(back);
        c.put32(c.r(30), keep(0, value & 65535));
    }
    void nextSample(Word back) {
        const Word cursor = keep(3, c.u32(c.r(31)));
        const Word end = keep(0, c.u32(c.r(13)));
        const Word next = keep(3, cursor + 2);
        c.compare_logical(0, next, end);
        c.put32(c.r(31), next);
        if (next > end) rollover(back);
    }
    static constexpr Word divide500 = 0x10624dd3;
    void positiveNoise(Word refill, unsigned reg, Word spill = 0) {
        const Word cursor = keep(7, c.u32(c.r(31)));
        c.set(3, 0x10620000);
        if (spill) c.set(4, divide500);
        const Word salt = keep(5, c.u32(c.r(30)));
        if (!spill) c.set(4, divide500);
        const Word draw = keep(6, c.u16(cursor));
        const Word next = keep(3, cursor + 2);
        const Word end = keep(0, c.u32(c.r(13)));
        const Word sum = keep(5, draw + salt);
        c.put32(c.r(31), next);
        const Word product = keep(4, high(divide500, sum));
        c.compare_logical(0, next, end);
        carry(product, 5);
        const Word multiple = sum - Word(Int(sum) % 500);
        c.set({{3, product >> 31}, {0, multiple}});
        c.set(reg, sum - multiple);
        if (spill) c.put32(at(spill), c.r(reg));
        if (next > end) rollover(refill);
    }
    Word evaluate(Word person, Word player, Word mode, unsigned negative, Word back) {
        const bool youth = mode == 0x1f00;
        const Word cursor = keep(youth ? 5 : 4, c.u32(c.r(31)));
        c.set(3, 0x10620000);
        const Word salt = keep(youth ? 6 : 5, c.u32(c.r(30)));
        c.set(youth ? 4 : 0, -1);
        const Word draw = keep(youth ? 7 : 6, c.u16(cursor));
        c.set(youth ? 5 : 4, divide500);
        c.set(youth ? 0 : 11, 0);
        c.set(3, person);
        c.put32(at(56), -1);
        const Word sum = keep(youth ? 11 : 0, draw + salt);
        const Word product = keep(6, high(divide500, sum));
        c.set(4, player);
        c.put32(at(64), 0);
        c.set({{10, scout()}, {5, 0}});
        c.put32(at(60), 0);
        c.put32(at(68), 0);
        carry(product, 5);
        c.set({{7, Word(Int(product) >> 5)}, {8, product >> 31}, {6, 0}});
        c.put32(at(72), 0);
        const Word multiple = keep(12, sum - Word(Int(sum) % 500));
        c.set(7, mode);
        c.put32(at(76), 0);
        c.set({{8, 0}, {9, 0}});
        c.put32(at(80), 0);
        c.set(negative, sum - multiple);
        return invoke<0x10211e70>(back);
    }

    // Each multiplier truncates separately. Keep both eight-byte
    // temporaries live for the imported FP status and stack observers.
    void scale(unsigned reg, Word coefficient, bool reverse = false) {
        const Word from = at(scratch + (reverse ? 8 : 0));
        const Word dest = at(scratch + (reverse ? 0 : 8));
        c.set({{3, biased(c.r(reg))}, {0, exponent}});
        c.put32(from + 4, c.r(3));
        c.set_f(1, factor(8));
        c.put32(from, exponent);
        c.set_f(2, factor(coefficient));
        c.set_f(0, c.f64(from));
        c.set_f(0, fp.fsub(c.f(0), c.f(1)));
        c.set_f(0, fp.fmul(c.f(2), c.f(0)));
        c.put64(dest, fp.fctiwz(0, c.f(0)));
        c.set(reg, c.u32(dest + 4));
    }
    void strengths(unsigned score, Int five, Int two, bool first = false) {
        if (above(five, 75) && above(two, 30)) scale(score, 16, first);
        else if (above(five, 65) && above(two, 24)) scale(score, 24);
        else if (above(five, 50) && above(two, 24)) scale(score, 32);
    }
    void weaknesses(unsigned score, Int five, Int two, bool youth) {
        if (below(two, 15)) scale(score, 40);
        else if (below(two, youth ? 24 : 20)) scale(score, 48);
        if (below(five, youth ? 30 : 25)) scale(score, youth ? 40 : 56);
        else if (below(five, youth ? 45 : 40)) scale(score, youth ? 64 : 48);
    }
    bool greater(unsigned left, unsigned right) {
        fp.fcmp(0, c.f(left), c.f(right));
        return c.cr(0) & 4;
    }
    bool interested(Word person, Word back, bool local = false) {
        const Word cell = load(3, -0x7b40);
        c.set({{4, person}, {5, club()}, {6, !local}});
        const Word manager = keep(3, c.u32(cell));
        c.set({{7, 0}, {8, local ? 5u : 1u}, {9, 0}});
        invoke<0x10369080>(back, {c.u32(manager + 2440)});
        c.set_f(0, factor(local ? 104 : 80));
        fp.fcmp(0, c.f(1), c.f(0));
        if (c.cr(0) & 4) c.set_cr(0, c.cr(0) | 2);
        return c.cr(0) & 2;
    }

    bool threshold(Word score, Word coefficient, unsigned cutoff) {
        const Word a = at(scratch), b = a + 8;
        c.set({{3, exponent}, {0, biased(benchmark())}});
        c.put32(b + 4, c.r(0));
        c.set(0, biased(score));
        c.set_f(3, factor(8));
        c.put32(b, exponent);
        c.set_f(1, factor(coefficient));
        c.set_f(0, c.f64(b));
        c.put32(a + 4, c.r(0));
        c.set_f(0, fp.fsub(c.f(0), c.f(3)));
        c.put32(a, exponent);
        c.set_f(2, c.f64(a));
        c.set_f(cutoff, fp.fmul(c.f(1), c.f(0)));
        c.set_f(0, fp.fsub(c.f(2), c.f(3)));
        return greater(0, cutoff);
    }
    bool passes() {
        constexpr unsigned cutoff = individual ? 31 : 1;
        if (threshold(current(), 72, cutoff)) return true;
        c.set(0, biased(potential()));
        c.put32(at(scratch), exponent);
        c.put32(at(scratch + 4), c.r(0));
        c.set_f(0, c.f64(at(scratch)));
        c.set_f(0, fp.fsub(c.f(0), c.f(3)));
        return greater(0, cutoff);
    }
    bool clubCutoff(Word score, Word extra) {
        const Word reputation = keep(0, c.i16(club() + 492));
        const Word doubled = keep(3, reputation * 2);
        return above(Int(score), keep(0, doubled + extra));
    }
    bool top(Word score, bool future) {
        if (!future) return threshold(score, 16, 4);
        c.set({{3, biased(score)}, {0, exponent}});
        c.put32(at(scratch + 4), c.r(3));
        c.set_f(1, factor(8));
        c.put32(at(scratch), exponent);
        c.set_f(0, c.f64(at(scratch)));
        c.set_f(0, fp.fsub(c.f(0), c.f(1)));
        return greater(0, 4);
    }
    bool full(Word score) {
        const Word a = at(scratch), b = a + 8;
        c.set({{3, exponent}, {4, biased(score)}, {0, biased(benchmark())}});
        c.put32(a + 4, c.r(4));
        c.set_f(2, factor(8));
        c.put32(a, exponent);
        c.set_f(0, c.f64(a));
        c.put32(b + 4, c.r(0));
        c.set_f(1, fp.fsub(c.f(0), c.f(2)));
        c.put32(b, exponent);
        c.set_f(0, c.f64(b));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        return greater(1, 0);
    }
    bool partial(Word coefficient) {
        const Word a = at(scratch), b = a + 8;
        c.put32(b + 4, c.r(0));
        if (coefficient == 88) {
            c.set_f(3, factor(8));
            c.put32(b, exponent);
            c.set_f(1, factor(coefficient));
        } else {
            c.set_f(1, factor(coefficient));
            c.put32(b, exponent);
        }
        c.set_f(0, c.f64(b));
        c.put32(a + 4, c.r(4));
        c.set_f(0, fp.fsub(c.f(0), c.f(3)));
        c.put32(a, exponent);
        c.set_f(2, c.f64(a));
        c.set_f(0, fp.fmul(c.f(1), c.f(0)));
        c.set_f(1, fp.fsub(c.f(2), c.f(3)));
        return greater(1, 0);
    }
    Word stars(Word score, bool future) {
        if (top(score, future) && clubCutoff(score, 12750)) return 5;
        if (full(score) && clubCutoff(score, future ? 10500 : 10750)) return 4;
        c.set({{3, exponent}, {0, biased(benchmark())}, {4, biased(score)}});
        if (partial(88)) return 3;
        if (partial(96)) return 2;
        if constexpr (!individual) return partial(72);
        else {
            c.put32(at(scratch + 4), c.r(4));
            c.put32(at(scratch), exponent);
            c.set_f(0, c.f64(at(scratch)));
            c.set_f(0, fp.fsub(c.f(0), c.f(3)));
            return greater(0, 31);
        }
    }
    void grade(Result row) {
        c.put8(row.base + 44, keep(0, stars(current(), false)));
        c.put8(row.base + 45, keep(0, stars(potential(), true)));
    }
};
} // namespace cm::aot::player_search

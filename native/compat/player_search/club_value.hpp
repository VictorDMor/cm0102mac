#pragma once
#include "search.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::player_search {
// The optional input is a signed halfword. The separate output pointer
// receives the adjusted rating as a full word, before financial modifiers.
struct ClubValue : Search {
    using Search::Search;
    guest::Fpu fp{c};
    static constexpr Word exponent = 0x43300000;
    static Word biased(Word value) { return value ^ 0x80000000; }
    Word club() const { return c.r(25); }
    Word constants() const { return c.r(30); }
    Word at(Word offset) const { return c.sp() + offset; }
    double factor(Word offset) const { return c.f64(constants() + offset); }

    Word integer(unsigned reg, Word offset, unsigned source = 0) {
        original_fctiwz(c.s, guest::reg::fpr(0), guest::reg::fpr(source));
        c.put64(at(offset), c.s.r<8>(guest::reg::fpr(0)));
        return keep(reg, c.u32(at(offset + 4)));
    }

    Int baseRating() {
        const Word amount = keep(3, c.u32(club() + 12));
        c.set(0, exponent);
        const Word reputation = keep(4, c.i16(club() + 492));
        c.set(6, biased(amount));
        c.put32(at(80), exponent);
        c.set_f(2, factor(8));
        c.set(3, reputation);
        c.put32(at(84), biased(amount));
        c.set(6, reputation);
        c.set_f(3, factor(168));
        c.set_f(1, c.f64(at(80)));
        c.set_f(0, factor(176));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.multiply_add(0x102fd6c8, c.f(3), c.f(1), c.f(0)));
        const Int value = keep(8, std::int16_t(integer(0, 72)));
        c.compare(0, Int(reputation), value);
        if (Int(reputation) > value) return Int(keep(0, reputation));
        c.compare(0, value, 10000);
        return Int(keep(0, std::min(value, 10000)));
    }

    // Both comparisons use the unadjusted reputation, including when
    // the first already raised the two weighted terms.
    void raiseForDivision(Word division, bool previous) {
        const Word multiplier = 0x10624dd3;
        c.set(8, 0x10620000);
        const Int level = keep(previous ? 9 : 10, c.i16(division + 24));
        const Word product = high(multiplier, c.r(6));
        carry(product, 5);
        const Int threshold = Int(c.r(6)) / 500;
        c.set(previous ? 7 : 8, threshold);
        c.set(previous ? 8 : 9, product >> 31);
        c.compare(0, level, threshold);
        if (level > threshold) {
            if (previous) c.set(3, Word(level) * 600);
            else c.set({{4, Word(level) * 500}, {3, Word(level) * 500}});
        }
    }
    Int rating() {
        const Int previous = keep(0, c.u32(club() + 20));
        c.compare(0, previous, -1);
        if (previous >= 0) {
            const Word cell = load(3, -0x7bbc);
            const Word offset = keep(0, Word(previous) * 108);
            c.set(7, c.u32(cell) + offset);
        }
        if (present(c.r(5))) return Int(keep(28, c.i16(c.r(5))));

        const Int base = baseRating();
        const Word division = keep(9, c.u32(club() + 48));
        c.set(0, base);
        if (present(division)) raiseForDivision(division, false);
        if (present(c.r(7))) raiseForDivision(c.r(7), true);
        const Word reputation = c.r(6), current = c.r(4), last = c.r(3);
        c.compare(0, Int(current), 8000);
        if (Int(current) < 8000) {
            c.set({{7, current * 3}, {4, reputation * 8}, {3, reputation * 8 + last * 4 + current * 3}});
        } else {
            c.set({{6, reputation * 7}, {4, current * 4}, {3, reputation * 7 + last * 4 + current * 4}});
        }
        const Int sum = Int(Word(base) + c.r(3));
        c.set(0, sum >> 4);
        // The intermediate arithmetic shift rounds toward -infinity.
        // The following carry adjustment restores truncation toward zero.
        c.s.wr<1>(guest::reg::xer_ca, sum < 0 && sum > -16);
        return Int(keep(28, sum / 16));
    }

    Int half(unsigned reg, Int value) {
        const Word rounded = keep(0, Word(value) + (Word(value) >> 31));
        carry(rounded, 1);
        return Int(keep(reg, Int(rounded) >> 1));
    }
    Int linear(Word site, Word slope, Word intercept) {
        c.set({{3, biased(c.r(28))}, {0, exponent}});
        c.put32(at(76), c.r(3));
        c.set_f(2, factor(8));
        c.put32(at(72), exponent);
        c.set_f(3, factor(slope));
        c.set_f(1, c.f64(at(72)));
        c.set_f(0, factor(intercept));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.multiply_add(site, c.f(3), c.f(1), c.f(0)));
        return Int(integer(27, 80));
    }
    Int price(Int score) {
        c.compare(0, score, 9000);
        if (score > 9000) return Int(keep(27, keep(3, Word(score) * 3) + 7500));
        c.compare(0, score, 7000);
        if (score > 7000) return linear(0x102fd80c, 184, 192);
        c.compare(0, score, 5000);
        if (score > 5000) return linear(0x102fd84c, 208, 200);
        c.compare(0, score, 3000);
        if (score > 3000) return Int(keep(27, keep(3, Word(score) * 5) - 5000));
        return linear(0x102fd898, 224, 216);
    }

    // Each threshold rechecks the live division and active table.
    Word active(unsigned reg) {
        const Word division = keep(reg, c.u32(club() + 48));
        if (!present(division)) return 0;
        const Word id = keep(0, c.u32(division));
        const Word table = keep(4, c.u32(c.r(31)));
        const Word offset = keep(0, id * 4);
        return present(keep(0, c.u32(table + offset))) ? division : 0;
    }
    void discount(Word division, Int status) {
        const Word level = keep(5, c.i16(division + 24));
        c.set(4, exponent);
        c.put32(at(72), exponent);
        c.set({{0, Word(status)}, {3, biased(level)}});
        c.set_f(2, factor(8));
        c.put32(at(76), c.r(3));
        c.set_f(3, factor(248));
        c.set_f(1, c.f64(at(72)));
        c.set_f(0, factor(240));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.multiply_add(0x102fd9f8, c.f(3), c.f(1), c.f(0)));
        const Word threshold = integer(3, 80);
        const Int difference = keep(3, std::int8_t(keep(0, Word(status) - threshold)));
        record(difference);
        if (difference >= 0) return;
        c.set(0, biased(c.r(27)));
        c.put32(at(72), exponent);
        c.compare(0, difference, -10);
        c.set_f(3, factor(112));
        c.put32(at(76), c.r(0));
        c.set(0, -10);
        c.set_f(0, c.f64(at(72)));
        c.set_f(4, fp.fsub(c.f(0), c.f(2)));
        c.set({{3, biased(std::max(difference, -10))}, {0, exponent}});
        c.put32(at(84), c.r(3));
        c.set_f(2, factor(8));
        c.put32(at(80), exponent);
        c.set_f(0, factor(240));
        c.set_f(1, c.f64(at(80)));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.fdiv(c.f(1), c.f(0)));
        c.set_f(0, fp.fadd(c.f(3), c.f(0)));
        c.set_f(0, fp.fmul(c.f(4), c.f(0)));
        integer(27, 64);
    }

    // Positive modifiers take the greater of a percentage and a fixed
    // increase. Negative modifiers take the smaller after a reduction.
    void adjust(Int change) {
        const bool up = change > 0, highest = change == 2;
        const Word amount = change == 2 ? 250 : change == 1 ? 125 : change == -1 ? Word(-500) : Word(-1000);
        const Word coefficient = change == 2 ? 256 : change == 1 ? 264 : change == -1 ? 32 : 24;
        const Word start = highest ? 64 : 56;
        const Word value = c.r(27);
        c.set({{3, exponent}, {0, biased(value)}});
        c.put32(at(start + 4), c.r(0));
        c.set(0, biased(value + amount));
        c.set_f(2, factor(8));
        c.put32(at(start), exponent);
        c.set_f(up ? 3 : 0, factor(coefficient));
        c.set_f(up ? 0 : 1, c.f64(at(start)));
        c.put32(at(start + 12), c.r(0));
        c.set_f(1, fp.fsub(c.f(up ? 0 : 1), c.f(2)));
        c.put32(at(start + 8), exponent);
        if (!up) c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        c.set_f(0, c.f64(at(start + 8)));
        if (up) c.set_f(1, fp.fmul(c.f(3), c.f(1)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        fp.fcmp(0, c.f(1), c.f(0));
        if (!(up ? c.f(1) > c.f(0) : c.f(1) < c.f(0))) {
            c.put32(at(start + 20), c.r(0));
            c.put32(at(start + 16), exponent);
            c.set_f(0, c.f64(at(start + 16)));
            c.set_f(1, fp.fsub(c.f(0), c.f(2)));
        }
        integer(27, highest ? 56 : 80, 1);
    }
    void divide() {
        c.set({{3, biased(c.r(27))}, {0, exponent}});
        c.put32(at(76), c.r(3));
        c.set_f(2, factor(8));
        c.put32(at(72), exponent);
        c.set_f(0, factor(232));
        c.set_f(1, c.f64(at(72)));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set_f(0, fp.fdiv(c.f(1), c.f(0)));
        integer(27, 80);
    }
    bool account(Word back) {
        const Word manager = keep(3, c.u32(c.r(29)));
        return present(invoke<0x10103510>(back, {manager, club()}));
    }
    void financial() {
        const Int status = keep(0, std::int8_t(invoke<0x100c9070>(0x102fd8c0, {club(), 0, 0})));
        c.compare(0, status, 16);
        if (status < 16 && active(4)) {
            half(27, Int(c.r(27)));
            return;
        }
        c.set(0, status);
        c.compare(0, status, 20);
        if (status < 20 && active(4)) {
            if (!account(0x102fd93c)) return;
            const Int change = keep(0, std::int8_t(invoke<0x100f55b0>(0x102fd948)));
            c.compare(0, change, -1);
            if (change == -1) divide();
            else if (change < -1) {
                c.compare(0, change, -2);
                if (change == -2) half(27, Int(c.r(27)));
            }
            return;
        }
        if (const Word division = active(5)) discount(division, status);
        if (!account(0x102fda80)) return;
        const Int change = keep(0, std::int8_t(invoke<0x100f55b0>(0x102fda8c)));
        record(change);
        if (change) {
            c.compare(0, change, change < 0 ? -2 : 2);
            if (change >= -2 && change <= 2) adjust(change);
        }
    }
};

inline void clubValue(State& s, Port* port) {
    ClubValue f(s, 0x102fd640, port);
    auto& c = f.c;
    f.save<25>();
    f.load(29, -0x7ab8);
    c.set(25, c.r(3));
    f.load(30, -0x507c);
    const Word output = f.keep(26, c.r(4));
    f.load(31, -0x7b5c);
    c.set(7, 0);
    f.push(0x80);
    const Int score = f.rating();
    const Word professional = f.keep(0, c.u8(f.club() + 573));
    c.compare(0, professional, 1);
    f.price(professional == 1 ? score : f.half(28, score));
    if (!f.present(c.r(5))) f.financial();
    const Int value = c.r(27);
    c.compare(0, value, 500);
    if (value < 500) c.set(27, 500);
    if (f.present(output)) c.put32(output, c.r(28));
    f.finish<25>(0x80, c.r(27));
}
} // namespace cm::aot::player_search

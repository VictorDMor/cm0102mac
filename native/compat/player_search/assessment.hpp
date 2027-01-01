#pragma once
#include "search.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::player_search {
struct Assessment : Search {
    using Search::Search;

    Word tenure(Word who, Word back) {
        c.set(4, c.u32(who + 76));
        c.set(3, c.r(31));
        c.set(5, c.u32(who + 80));
        return invoke<0x10718130>(back);
    }
    bool established(Word who, Word back) {
        const Int days = tenure(who, back);
        c.compare(0, days, 150);
        return days > 150;
    }

    void familiarity(Word scout, Word player) {
        const Word value = invoke<0x100cdef0>(0x102ff3fc, {player, scout, 0});
        const Word club = keep(4, c.u32(scout + 36));
        c.set(27, value);
        const Word team = keep(0, c.u32(player + 36));
        c.compare_logical(0, club, team);
        if (club != team || !established(scout, 0x102ff420) || !established(player, 0x102ff438)) return;

        // Both dates are re-read before each call. The club bonus
        // uses the larger of the scaled score and a tenure floor.
        guest::Fpu fp(c);
        constexpr Word exponent = 0x43300000;
        const Word duration = tenure(player, 0x102ff450);
        const Word score = keep(0, std::int16_t(value));
        c.set({{4, exponent}, {5, duration * 5}});
        const Word constants = load(3, -0x507c);
        c.set(0, score ^ 0x80000000);
        c.put32(c.sp() + 72, exponent);
        c.set_f(3, c.f64(constants + 8));
        c.put32(c.sp() + 76, c.r(0));
        c.set(0, duration * 5 + 6500);
        c.set_f(1, c.f64(constants + 232));
        c.set_f(0, c.f64(c.sp() + 72));
        c.put32(c.sp() + 84, keep(0, c.r(0) ^ 0x80000000));
        c.set_f(0, fp.fsub(c.f(0), c.f(3)));
        c.put32(c.sp() + 80, exponent);
        c.set_f(2, c.f64(c.sp() + 80));
        c.set_f(1, fp.fmul(c.f(1), c.f(0)));
        c.set_f(0, fp.fsub(c.f(2), c.f(3)));
        fp.fcmp(0, c.f(0), c.f(1));
        if (c.f(0) > c.f(1)) {
            const Word extra = keep(4, tenure(player, 0x102ff4b0) * 5);
            c.set(0, exponent);
            const Word pool = load(3, -0x507c);
            c.put32(c.sp() + 64, exponent);
            c.set(0, extra + 6500);
            c.set_f(1, c.f64(pool + 8));
            c.put32(c.sp() + 68, keep(0, c.r(0) ^ 0x80000000));
            c.set_f(0, c.f64(c.sp() + 64));
            c.set_f(1, fp.fsub(c.f(0), c.f(1)));
        }
        original_fctiwz(c.s, guest::reg::fpr(0), guest::reg::fpr(1));
        c.put64(c.sp() + 56, c.s.r<8>(guest::reg::fpr(0)));
        c.set(27, c.u32(c.sp() + 60));
    }

    void threshold(Word player, Word trait) {
        const Int age = std::int8_t(c.i16(player + 92));
        const Int delta = keep(3, std::int8_t(trait) - 12);
        c.set(0, age);
        c.compare(0, age, 22);
        c.s.wr<1>(guest::reg::xer_ca, Word(delta) <= 23);
        Int limit = 23 - delta;
        if (age < 22) {
            c.s.wr<1>(guest::reg::xer_ca, Word(age) <= 22);
            limit += keep(0, (22 - age) * 2);
        }
        c.set(30, limit);
    }

    bool decide(Word scout, Word player) {
        const Int known = keep(0, std::int16_t(c.r(27)));
        c.compare(0, known, 5000);
        if (known > 5000) {
            const Int gap = 10000 - known;
            const Word product = high(0x10624dd3, gap);
            carry(product, 6);
            c.set({{3, product >> 31}, {0, Word(gap / 1000)}, {30, c.r(30) - Word(gap / 1000)}});
        }
        const Word coach = keep(3, c.u32(scout + 28));
        const Int rating = std::int8_t(invoke<0x100d2f50>(0x102ff51c, {coach, c.u8(coach + 57)}));
        const Word distance = invoke<0x10775540>(0x102ff528, {Word(rating - 10)});
        const Word first = keep(6, c.u32(scout));
        c.set(4, 0x78780000);
        const Word second = keep(5, c.u32(player));
        const Word sum = first + second;
        const Word spread = keep(7, distance * 4);
        c.set(4, sum);
        carry(high(0x78787879, sum), 3);
        const Int score = keep(0, keep(3, Word(Int(sum) % 17) + spread) - 8);
        c.compare(0, score, Int(c.r(30)));
        return score > Int(c.r(30));
    }
};

inline void noticesTrait(State& s, Port* port) {
    Assessment f(s, 0x102ff390, port);
    auto& c = f.c;
    f.save<27>();
    const Word scout = f.keep(28, c.r(3));
    f.record(scout);
    f.load(31, -0x7b80);
    const Word player = f.keep(29, c.r(4));
    f.push(0x70);
    if (!scout || !f.present(f.keep(0, c.u32(scout + 28)))) return f.finish<27>(0x70, 0);
    f.threshold(player, c.r(5));
    f.familiarity(scout, player);
    f.finish<27>(0x70, f.decide(scout, player));
}
} // namespace cm::aot::player_search

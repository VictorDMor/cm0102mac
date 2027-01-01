#pragma once
#include "ranking.hpp"

namespace cm::aot::year_ratings {

// Two further orders use the third score plus five points per goal and
// three per assist. Both start with the per-appearance average. The club
// order multiplies by club reputation and ability, the other by individual
// home reputation with one possible personality adjustment.
struct Attack : Ranking {
    using Ranking::Ranking;

    struct Pair {
        Word people, first, second;
    };

    template<bool Club> Pair perGame(int a, int b) {
        const auto goals = left.goals(), assists = left.assists();
        const auto otherGoals = right.goals(), otherAssists = right.assists();
        const auto base = left.score(2), otherBase = right.score(2);
        if constexpr (Club) {
            c.set({{12, exponent}, {11, biased(a)}, {7, biased(b)}, {10, Word(otherBase)}});
            c.set(31, c.toc(-0x49e0));
        } else {
            c.set({{11, exponent}, {10, biased(a)}, {0, biased(b)}, {9, Word(otherBase)}});
        }
        Word firstKey = 0;
        if constexpr (!Club) firstKey = left.id();
        const auto staff = c.toc(-0x7be0);
        c.put32(sp - 24, exponent);
        if constexpr (Club) firstKey = left.id();
        else c.set(12, right.id());
        c.put32(sp - 28, biased(a));
        c.set_f(3, c.f64(c.r(Club ? 31 : 5) + 16));
        c.put32(sp - 20, biased(base + 5 * goals + 3 * assists));
        const auto people = c.u32(staff);
        const auto first = firstKey * 112;
        c.set(Club ? 11 : 8, people);
        if constexpr (Club) c.set(9, Word(5 * otherGoals));
        c.put32(sp - 32, exponent);
        c.set_f(1, c.f64(sp - 24));
        if constexpr (Club) c.set(6, people + 36);
        c.set_f(0, c.f64(sp - 32));
        c.put32(sp - 40, exponent);
        c.set_f(2, fp.fsubs(c.f(1), c.f(3)));
        const Word other = biased(otherBase + 5 * otherGoals + 3 * otherAssists);
        if constexpr (Club) c.put32(sp - 36, other);
        c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
        if constexpr (!Club) c.put32(sp - 36, other);
        c.set_f(1, c.f64(sp - 40));
        if constexpr (Club) c.put32(sp - 44, biased(b));
        c.set_f(4, fp.fdivs(c.f(2), c.f(0)));
        if constexpr (!Club) c.put32(sp - 44, biased(b));
        c.set(Club ? 8 : 4, Club ? first : people + first);
        c.set(3, c.u32(people + first + (Club ? 36 : 20)));
        if constexpr (!Club) c.set(0, c.r(12) * 112);
        c.put32(sp - 48, exponent);
        if constexpr (Club) c.compare_logical(0, c.r(3), 0);
        c.set_f(0, c.f64(sp - 48));
        c.set_f(1, fp.fsubs(c.f(1), c.f(3)));
        if constexpr (!Club) {
            c.compare_logical(0, c.r(3), 0);
            c.set(7, people + c.r(0));
        }
        c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
        c.set_f(5, fp.fdivs(c.f(1), c.f(0)));
        return {people, people + first, Club ? 0 : c.r(7)};
    }

    void apply(unsigned score, unsigned bias) {
        c.set_f(1, fp.fsubs(c.f(1), c.f(bias)));
        c.set_f(0, fp.fdivs(c.f(1), c.f(0)));
        c.set_f(score, fp.fmuls(c.f(score), c.f(0)));
    }

    void scale(Word address, Word offset, Word slot, Word divisor, unsigned score) {
        c.set(3, address);
        c.compare_logical(0, address, 0);
        if (!address) return;
        c.set(3, Word(c.i16(address + offset)));
        c.set(0, exponent);
        c.set(4, c.toc(-0x49e0));
        c.set(3, biased(Int(c.r(3))));
        c.put32(sp - slot, exponent);
        c.set_f(2, c.f64(c.r(4) + 16));
        c.put32(sp - slot + 4, c.r(3));
        c.set_f(0, c.f32(c.r(5) + divisor));
        c.set_f(1, c.f64(sp - slot));
        apply(score, 2);
    }

    void clubs(int a, int b) {
        const auto pair = perGame<true>(a, b);
        if (c.r(3)) {
            const int reputation = c.i16(c.r(3) + 0x1ec);
            c.put32(sp - 56, exponent);
            c.set_f(0, c.f32(c.r(5) + 12));
            c.put32(sp - 52, biased(reputation));
            c.set_f(1, c.f64(sp - 56));
            apply(4, 3);
        }
        c.set(0, right.id());
        c.set(7, c.r(0) * 112);
        const Word second = pair.people + c.r(7);
        scale(c.u32(second + 36), 0x1ec, 64, 12, 5);
        c.set(6, pair.people + 20);
        scale(c.u32(pair.first + 20), 4, 72, 16, 4);
        scale(c.u32(second + 20), 4, 80, 16, 5);
    }

    void reputation(unsigned score, unsigned bias, unsigned factor) {
        c.set_f(1, fp.fsubs(c.f(1), c.f(bias)));
        c.set_f(0, fp.fdivs(c.f(1), c.f(0)));
        c.set_f(0, fp.fadd(c.f(factor), c.f(0)));
        c.set_f(0, fp.frsp(c.f(0)));
        c.set_f(score, fp.fmuls(c.f(score), c.f(0)));
    }

    void personality(Word person, unsigned score) {
        for (Word offset : {0x64, 0x65, 0x68}) {
            c.set(0, Word(c.i8(person + offset)));
            c.compare(0, Int(c.r(0)), 10);
            if (Int(c.r(0)) < 10) {
                c.set_f(0, c.f32(c.r(6) + 20));
                c.set_f(score, fp.fmuls(c.f(score), c.f(0)));
                break;
            }
        }
    }

    void individual(int a, int b) {
        const auto pair = perGame<false>(a, b);
        if (c.r(3)) {
            const int home = c.i16(c.r(3) + 10);
            c.put32(sp - 56, exponent);
            c.set_f(0, c.f32(c.r(6) + 12));
            c.put32(sp - 52, biased(home));
            c.set_f(2, c.f64(c.r(5) + 24));
            c.set_f(1, c.f64(sp - 56));
            reputation(4, 3, 2);
        }
        c.set(3, c.u32(pair.second + 20));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(3, biased(c.i16(c.r(3) + 10)));
            c.put32(sp - 64, exponent);
            c.set_f(2, c.f64(c.r(5) + 16));
            c.put32(sp - 60, c.r(3));
            c.set_f(0, c.f32(c.r(6) + 12));
            c.set_f(1, c.f64(sp - 64));
            c.set_f(3, c.f64(c.r(5) + 24));
            reputation(5, 2, 3);
        }
        personality(pair.first, 4);
        personality(pair.second, 5);
    }

    template<bool Club> void run() {
        spill(31);
        c.set(Club ? 5 : 6, c.toc(-0x49e4));
        spill(30);
        if constexpr (!Club) c.set(5, c.toc(-0x49e0));
        spill(29);
        if constexpr (!Club) spill(28);
        const auto a = left.appearances();
        c.set(0, std::uint8_t(a));
        c.set(Club ? 8 : 7, Word(a));
        c.compare(0, a, 3);
        const auto b = right.appearances();
        if (eligible(a, b, Club ? 7 : 12)) {
            if constexpr (Club) clubs(a, b);
            else individual(a, b);
            compat::award_ranking::descending(c, c.f(4), c.f(5));
        }
        for (unsigned reg = 31; reg >= (Club ? 29u : 28u); --reg)
            c.set(reg, c.u32(sp - 4 * (32 - reg)));
        c.finish();
    }
};

inline void rankByClub(State& s, Port* port) { Attack(s, 0x1044f970, port).run<true>(); }
inline void rankByReputation(State& s, Port* port) { Attack(s, 0x1044fc80, port).run<false>(); }
} // namespace cm::aot::year_ratings

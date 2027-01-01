#pragma once
#include "history.hpp"
#include "compat/runtime/award_ranking.hpp"

namespace cm::aot::year_ratings {
struct Candidate {
    Cpu& c;
    Word row;
    Word id() const { return c.u32(row); }
    Word nation() const { return c.u32(row + 4); }
    int score(Word index) const { return c.i16(row + 8 + 2 * index); }
    int appearances() const { return c.i8(row + 14); }
    int goals() const { return c.i16(row + 16); }
    int assists() const { return c.i16(row + 18); }
    int total() const { return c.i16(row + 20); }
};

inline void rankByCards(State& s, Port* port) {
    Call f(s, 0x1044fba0, port);
    auto& c = f.c;
    const Candidate first{c, c.r(3)}, second{c, c.r(4)};
    compat::award_ranking::byAverage(c, first, second, -0x49e0, 16);
    c.finish();
}

struct Ranking : Call {
    using Call::Call;
    guest::Fpu fp{c};
    const Candidate left{c, c.r(3)}, right{c, c.r(4)};
    const Word sp = c.sp();
    static constexpr Word exponent = 0x43300000;
    static Word biased(int n) { return Word(n) ^ 0x80000000u; }

    bool eligible(int a, int b, unsigned rightRegister) {
        if (a >= 3) {
            c.set(0, std::uint8_t(b));
            c.set(rightRegister, Word(b));
        }
        return compat::award_ranking::ranked(c, a, b);
    }

    void position(Word player, Word weights, unsigned score) {
        c.compare_logical(0, player, 0);
        if (!player) return;
        const auto role = [&](Word offset) {
            c.set(0, Word(c.i8(player + offset)));
            c.compare(0, Int(c.r(0)), 14);
            return Int(c.r(0)) > 14;
        };
        Word offset;
        if (role(0x15)) offset = 0;
        else if (role(0x14)) offset = 4;
        else return;
        c.set_f(0, c.f32(weights + offset));
        c.set_f(score, fp.fmuls(c.f(score), c.f(0)));
    }

    // All three performance orders double one of the three scores,
    // add the other two and the goals, and divide by appearances.
    // The appearance bonus is computed in double before rounding.
    void participation(int a, int b, Word slot, Word constants, Word primary, Word& lhs, Word& rhs) {
        c.put32(slot + 4, biased(a));
        lhs = Word(left.score(primary)) * 2;
        c.put32(slot, exponent);
        c.set_f(5, c.f64(constants + 16));
        c.set_f(0, c.f64(slot));
        c.put32(slot - 4, biased(b));
        c.set_f(1, fp.fsub(c.f(0), c.f(5)));
        c.set_f(2, c.f64(constants + 8));
        c.put32(slot - 8, exponent);
        rhs = Word(right.score(primary)) * 2;
        c.set_f(0, c.f64(slot - 8));
        c.set_f(1, fp.fdiv(c.f(1), c.f(2)));
    }

    void averages(unsigned rhs) {
        c.set_f(3, fp.fsubs(c.f(3), c.f(5)));
        c.set_f(2, fp.fsubs(c.f(2), c.f(5)));
        c.set_f(4, fp.fadds(c.f(4), c.f(1)));
        c.set_f(rhs, fp.fdivs(c.f(3), c.f(2)));
        c.set_f(rhs, fp.fadds(c.f(rhs), c.f(0)));
    }

    void scores(Word primary, int a, int b) {
        c.set({{11, exponent}, {10, biased(a)}, {7, biased(b)}});
        Word lhs, rhs;
        participation(a, b, sp - 48, c.r(31), primary, lhs, rhs);
        lhs += left.score(1 - primary);
        const int other = right.score(1 - primary);
        c.set_f(3, c.f64(c.r(31)));
        c.set_f(0, fp.fsub(c.f(0), c.f(5)));
        const int third = left.score(2);
        c.set_f(1, fp.fmul(c.f(3), c.f(1)));
        const auto people = c.toc(-0x7be0);
        const auto first = left.id();
        rhs += other;
        c.set_f(0, fp.fdiv(c.f(0), c.f(2)));
        rhs += right.score(2);
        const auto playerCell = c.u32(people) + 20;
        lhs += third;
        c.set(12, lhs);
        const int firstGoals = left.goals();
        const int nextGoals = right.goals();
        c.set(9, biased(Int(lhs + firstGoals)));
        c.set_f(0, fp.fmul(c.f(3), c.f(0)));
        c.put32(sp - 12, c.r(9));
        c.set(3, biased(Int(rhs + nextGoals)));
        c.set_f(1, fp.frsp(c.f(1)));
        c.put32(sp - 16, exponent);
        c.set_f(2, c.f64(sp - 16));
        c.set({{0, first * 112}, {8, playerCell}});
        c.put32(sp - 20, c.r(10));
        c.set_f(4, fp.fsubs(c.f(2), c.f(5)));
        c.put32(sp - 24, exponent);
        c.set_f(0, fp.frsp(c.f(0)));
        c.set(6, c.u32(playerCell + c.r(0)));
        c.set_f(2, c.f64(sp - 24));
        c.put32(sp - 28, c.r(3));
        c.compare_logical(0, c.r(6), 0);
        c.set_f(2, fp.fsubs(c.f(2), c.f(5)));
        c.put32(sp - 32, exponent);
        c.set_f(3, c.f64(sp - 32));
        c.set_f(4, fp.fdivs(c.f(4), c.f(2)));
        c.put32(sp - 36, c.r(7));
        c.put32(sp - 40, exponent);
        c.set_f(2, c.f64(sp - 40));
        averages(1);
        position(c.r(6), c.r(5), 4);
        c.set(0, right.id() * 112);
        c.set(3, c.u32(playerCell + c.r(0)));
        position(c.r(3), c.r(5), 1);
        compat::award_ranking::descending(c, c.f(4), c.f(1));
    }

    void compareScores(Word primary) {
        spill(31);
        c.set(5, c.toc(-0x49e4));
        const auto a = left.appearances();
        c.set(0, std::uint8_t(a));
        c.set(31, c.toc(-0x49e0));
        c.set(6, Word(a));
        c.compare(0, a, 3);
        const auto b = right.appearances();
        if (eligible(a, b, 0)) scores(primary, a, b);
        c.set(31, c.u32(sp - 4));
        c.finish();
    }
    void ability(Word player, Word slot, unsigned score) {
        c.compare_logical(0, player, 0);
        if (!player) return;
        c.set(3, Word(c.i16(player + 4)));
        c.set(0, exponent);
        c.put32(slot, c.r(0));
        c.set(0, biased(Int(c.r(3))));
        c.set_f(2, c.f64(c.r(5) + 16));
        c.put32(slot + 4, c.r(0));
        c.set_f(0, c.f32(c.r(6) + 8));
        c.set_f(1, c.f64(slot));
        c.set_f(1, fp.fsubs(c.f(1), c.f(2)));
        c.set_f(0, fp.fdivs(c.f(1), c.f(0)));
        c.set_f(score, fp.fmuls(c.f(score), c.f(0)));
    }

    void weightedScores(int a, int b) {
        c.set({{31, exponent}, {12, biased(a)}, {8, biased(b)}});
        Word lhs, rhs;
        participation(a, b, sp - 64, c.r(5), 2, lhs, rhs);
        c.set_f(3, c.f64(c.r(5)));
        const auto cell = c.toc(-0x7be0);
        const auto first = left.id();
        const auto players = c.u32(cell) + 20;
        c.set_f(0, fp.fsub(c.f(0), c.f(5)));
        const int secondScore = left.score(1);
        lhs += secondScore + left.score(0);
        c.set_f(1, fp.fmul(c.f(3), c.f(1)));
        const int other = right.score(1);
        c.set_f(0, fp.fdiv(c.f(0), c.f(2)));
        c.set(10, Word(other + right.score(0)));
        c.set(7, c.u32(players + first * 112));
        c.set_f(0, fp.fmul(c.f(3), c.f(0)));
        const auto firstGoals = left.goals();
        c.set(11, lhs);
        const auto otherGoals = right.goals();
        c.put32(sp - 32, exponent);
        c.set(9, lhs + firstGoals);
        c.set(3, biased(Int(c.r(9))));
        c.put32(sp - 36, c.r(12));
        c.set(0, biased(Int(rhs + c.r(10) + otherGoals)));
        c.set_f(1, fp.frsp(c.f(1)));
        c.put32(sp - 28, c.r(3));
        c.set_f(0, fp.frsp(c.f(0)));
        c.compare_logical(0, c.r(7), 0);
        c.put32(sp - 40, exponent);
        c.set_f(3, c.f64(sp - 32));
        c.set_f(2, c.f64(sp - 40));
        c.put32(sp - 44, c.r(0));
        c.set_f(4, fp.fsubs(c.f(3), c.f(5)));
        c.set_f(2, fp.fsubs(c.f(2), c.f(5)));
        c.put32(sp - 48, exponent);
        c.set_f(3, c.f64(sp - 48));
        c.set_f(4, fp.fdivs(c.f(4), c.f(2)));
        c.put32(sp - 52, c.r(8));
        c.put32(sp - 56, exponent);
        c.set_f(2, c.f64(sp - 56));
        averages(3);
        position(c.r(7), c.r(6), 4);
        c.set(0, right.id() * 112);
        c.set(4, c.u32(players + c.r(0)));
        position(c.r(4), c.r(6), 3);
        ability(c.r(7), sp - 72, 4);
        ability(c.r(4), sp - 64, 3);
        compat::award_ranking::descending(c, c.f(4), c.f(3));
    }

    void compareThird() {
        transfer<27, false>();
        c.set({{6, c.toc(-0x49e4)}, {5, c.toc(-0x49e0)}});
        const auto a = left.appearances();
        c.set({{0, std::uint8_t(a)}, {7, Word(a)}});
        c.compare(0, a, 3);
        const auto b = right.appearances();
        if (eligible(a, b, 0)) weightedScores(a, b);
        transfer<27, true>();
        c.finish();
    }

};

inline void rankFirst(State& s, Port* port) { Ranking(s, 0x1044f2b0, port).compareScores(0); }
inline void rankSecond(State& s, Port* port) { Ranking(s, 0x1044f4d0, port).compareScores(1); }
inline void rankThird(State& s, Port* port) { Ranking(s, 0x1044f6f0, port).compareThird(); }
} // namespace cm::aot::year_ratings

#pragma once
#include "guest_fpu.hpp"

namespace cm::aot::compat::award_ranking {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;

// All seven monthly and annual comparators put fewer than three
// appearances last, with no distinction between two such records.
inline bool ranked(Cpu& c, int left, int right) {
    if (left < 3) {
        c.set({{0, Word(right - 3)}, {3, right >= 3}, {4, Word(right >> 31)}, {5, Word(right)}});
        c.s.wr<1>(guest::reg::xer_ca, right < 0);
        return false;
    }
    c.compare(0, right, 3);
    if (right < 3) {
        c.set({{0, 0x80000000u + Word(left)}, {3, Word(-1)}});
        c.s.wr<1>(guest::reg::xer_ca, 0);
        return false;
    }
    return true;
}

inline void descending(Cpu& c, double left, double right) {
    guest::Fpu(c).fcmp(0, left, right);
    if (c.cr(0) & 4) c.set(3, Word(-1));
    else {
        Word conditions = 0;
        for (unsigned i = 0; i < 8; ++i) conditions = (conditions << 4) | (c.cr(i) & 15);
        c.set({{0, conditions}, {3, conditions >> 31}});
    }
}

// The monthly grade and annual card comparators have the same
// arithmetic, stack layout and register contract.
inline void byAverage(Cpu& c, auto first, auto second, int tocOffset, Word biasOffset) {
    const auto left = first.appearances();
    c.set({{0, std::uint8_t(left)}, {6, Word(left)}});
    c.compare(0, left, 3);
    const auto right = second.appearances();
    if (left >= 3) c.set({{0, std::uint8_t(right)}, {7, Word(right)}});
    if (!ranked(c, left, right)) return;

    // Materialize both signed sums and game counts through the caller's
    // four double slots. Keep the original single-precision divisions.
    const auto firstTotal = first.total();
    c.set({{0, Word(firstTotal)}, {5, 0x43300000}});
    const auto secondTotal = second.total();
    constexpr auto biased = [](Int x) { return Word(x) ^ 0x80000000; };
    c.set({{4, biased(left)}, {6, biased(firstTotal)}, {0, biased(right)}, {3, biased(secondTotal)}});
    c.set(7, c.toc(tocOffset));
    const auto sp = c.sp();
    c.put32(sp - 4, c.r(6));
    c.set_f(3, c.f64(c.r(7) + biasOffset));
    c.put32(sp - 8, 0x43300000);
    c.set_f(0, c.f64(sp - 8));
    c.put32(sp - 12, c.r(4));
    guest::Fpu fp(c);
    c.set_f(2, fp.fsubs(c.f(0), c.f(3)));
    c.put32(sp - 16, 0x43300000);
    c.set_f(0, c.f64(sp - 16));
    c.put32(sp - 20, c.r(3));
    c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
    c.put32(sp - 24, 0x43300000);
    c.set_f(1, c.f64(sp - 24));
    c.set_f(2, fp.fdivs(c.f(2), c.f(0)));
    c.put32(sp - 28, c.r(0));
    c.put32(sp - 32, 0x43300000);
    c.set_f(0, c.f64(sp - 32));
    c.set_f(1, fp.fsubs(c.f(1), c.f(3)));
    c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
    c.set_f(0, fp.fdivs(c.f(1), c.f(0)));
    descending(c, c.f(2), c.f(0));
}
} // namespace cm::aot::compat::award_ranking

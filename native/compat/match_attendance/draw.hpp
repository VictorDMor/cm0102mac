#pragma once
#include "call.hpp"

namespace cm::aot::match_attendance {
// This pool publishes the *next* cursor in r3 on refill. The match
// tendency pool uses a different calling convention at that boundary.
struct Draws {
    Call& call;
    guest::Cpu& c;
    const Word salt, first, end, cursor;

    explicit Draws(Call& owner)
        : call(owner), c(owner.c), salt(c.toc(-0x7b90)), first(c.toc(-0x7b8c)),
          end(c.toc(-0x7b88)), cursor(c.toc(-0x7b84)) {}

    void advance(Word back, Word next) {
        const auto last = c.u32(end);
        c.put32(cursor, next);
        c.compare_logical(0, next, last);
        if (next > last) {
            c.put32(cursor, first);
            c.set(3, next);
            call.invoke(0x1077b770, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
    }
    void advance(Word back) { advance(back, c.u32(cursor) + 2); }
    Int small(Int limit) const {
        const auto at = c.u32(cursor);
        const auto add = c.u32(salt);
        return random::bounded(c.u16(at) + add, limit);
    }

    // The large-bound paths share arithmetic, but spill their three
    // temporaries to different places and expose different arguments.
    struct Slots { Word bound, residue, result; };
    Word scaled(Int limit, Word pool, Slots slots, bool nested) {
        call.integer(slots.bound, Word(limit));
        const Word at = c.u32(cursor);
        const double scale = limit / c.f64(pool + 0x90);
        const Word sample = c.u16(at);
        const auto sum = sample + c.u32(salt);
        const Int residue = random::residue(sum);
        call.integer(slots.residue, Word(residue));
        call.convert(0, slots.result, scale * residue);
        const auto quotient = Word(Int(sum) / 65535);
        c.set({{5, 65535}, {7, sum}, {8, sample}});
        if (nested) {
            c.set({{4, Word(Int(sum) < 0)}, {6, 0x80008001}, {3, Word(random::correction_limit(limit))}});
        } else {
            c.set({{4, quotient}, {5, quotient * 65535}, {6, Word(Int(sum) < 0)}, {9, 0x43300000}});
        }
        return c.u32(c.sp() + slots.result + 4);
    }
    Int combine(Int limit, Word base, Int extra) const {
        const Int amount = Int(Word(extra) + 5);
        const Int raw = Int(base + Word(amount / 10));
        c.compare(0, raw, Int(Word(limit) - 1));
        const auto high = Int((std::int64_t(0x66666667) * amount) >> 32);
        c.s.wr<1>(guest::reg::xer_ca, high < 0 && (high & 3));
        c.set(4, Word(high < 0));
        return random::corrected(limit, base, extra);
    }
};

// 0x104b21b0. Signed bound in r3, result in r3. Zero draws for zero,
// one for a small bound and a second for nonzero scaled corrections.
// The 0x80 frame and cursor reset precede any refill that can interrupt.
inline void draw(State& s, SemanticDependencyDispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    guest::Frame frame(c, draw_entry, 0x80, {.first_gpr = 20});
    const auto limit = Int(c.r(3));
    Draws draws(call);
    const auto pool = c.toc(-0x46f0);
    c.set({{25, draws.salt}, {26, draws.first}, {27, draws.end}, {28, draws.cursor}, {29, pool}, {30, Word(limit)}});
    c.compare(0, limit, 0);
    if (!limit) return call.finish(frame, 0);
    draws.advance(0x104b2204);
    if (!random::scaled(limit)) {
        c.compare(0, limit, 0);
        return call.finish(frame, Word(draws.small(limit)));
    }

    const Word base = draws.scaled(limit, pool, {0x48, 0x40, 0x38}, false);
    const Int correction = random::correction_limit(limit);
    // The signed, wrapped tenfold product divided by 65535 has magnitude
    // at most 32768. The deeper unrolled arms and self-call cannot execute.
    Int extra = 0;
    if (correction) {
        c.set({{22, Word(correction)}, {31, base}});
        draws.advance(0x104b22f0);
        extra = draws.small(correction);
    }
    call.finish(frame, Word(draws.combine(limit, base, extra)));
}
} // namespace cm::aot::match_attendance

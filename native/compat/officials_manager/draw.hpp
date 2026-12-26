#pragma once
#include "call.hpp"
#include "compat/runtime/pooled_draw.hpp"
#include <optional>

namespace cm::aot::officials_manager {
inline void draw_index(State& s, SemanticDependencyDispatch* dispatch) {
    compat::pooled_draw<entry::draw_index, slot::constants>(s, dispatch);
}

// The inlined draws have the same mathematical rule, but their
// correction is a genuine function call with its own rollover and LR.
struct DrawFrame {
    Word bound, sample, converted;
};

class SelectionDraw {
    Call& call;
    guest::Cpu& c;
    Word cursor, salt;

    // Some callers keep the factors across the loop. The other form
    // opens the pool lazily and uses the cursor later in the conversion.
    void scale(Signed limit, std::optional<Word> cached, DrawFrame frame, unsigned result, Word back, bool final_pick) {
        guest::Fpu fp(c);
        const Word exponent = 0x43300000, biased = Word(limit) ^ 0x80000000;
        const Word tenfold = Word(limit) * 10;
        const Word bound = c.sp() + frame.bound, sample = c.sp() + frame.sample;
        c.set({{4, exponent}, {0, biased}});
        Word factors;
        if (!cached) {
            factors = c.toc(slot::constants);
            c.set({{3, factors}, {6, 0x80010000}});
            c.put32(bound + 4, biased);
            c.set(5, 0x10000);
            c.set_f(2, c.f64(factors + 8));
            c.set(6, 0x80008001);
            c.put32(bound, exponent);
            c.set(0, tenfold);
            c.set(7, c.u32(cursor));
        } else {
            factors = *cached;
            c.put32(bound + 4, biased);
            c.set(5, 0x80010000);
            c.set(7, c.u32(cursor));
            c.set(3, 0x10000);
            c.put32(bound, exponent);
            c.set(6, 0x80008001);
            c.set_f(2, c.f64(factors + 8));
            c.set(0, tenfold);
        }
        c.set(5, 65535);
        c.set_f(1, c.f64(bound));
        c.set_f(0, c.f64(factors));
        const auto high = call.high(0x80008001, tenfold);
        c.set(3, high);
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set(8, c.u16(c.r(7)));
        c.set(7, c.u32(salt));
        if (!cached) c.put32(sample, exponent);
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        if (cached) c.put32(sample, exponent);

        const auto sum = c.r(8) + c.r(7);
        const Word residue = engine::random::residue(sum);
        call.carry(tenfold + high, 15);
        c.set({{7, sum}, {4, sum - residue}, {3, Word(engine::random::correction_limit(limit))},
               {0, residue ^ 0x80000000}});
        c.put32(sample + 4, c.r(0));
        c.set_f(0, fp.fsub(c.f64(sample), c.f(2)));
        c.put64(c.sp() + frame.converted, fp.fctiwz(0, fp.fmul(c.f(1), c.f(0))));
        const Word base = c.u32(c.sp() + frame.converted + 4);
        c.set(result, base);
        call.invoke(entry::draw_index, back);
        const Signed extra = c.r(3);
        const Word rounded = Word(extra) + 5;
        call.carry(call.high(0x66666667, rounded), 2);
        const Word tenth = Signed(rounded) / 10;
        const Word last = Word(limit) - 1;
        if (final_pick) c.set({{3, rounded >> 31}, {0, tenth}, {4, last}});
        else c.set({{4, rounded >> 31}, {3, tenth}, {0, last}});
        c.compare(0, Signed(base + tenth), Signed(last));
        c.set(result, engine::random::corrected(limit, base, extra));
    }

public:
    SelectionDraw(Call& owner, Word position, Word bias)
        : call(owner), c(owner.cpu), cursor(position), salt(bias) {}

    void select(Signed limit, unsigned result, Word back, std::optional<Word> factors = {},
                DrawFrame frame = {0x48, 0x40, 0x38}, bool final_pick = false) {
        const bool above = limit > 65535;
        c.set(3, above ? 0x10000 : 0xffff0000);
        c.compare(0, limit, above ? 65535 : -65535);
        if (engine::random::scaled(limit)) return scale(limit, factors, frame, result, back, final_pick);
        c.set(0, 0xffff0001);
        c.set(3, c.u32(cursor));
        c.compare(0, limit, 0);
        c.set(0, c.u32(salt));
        const Word sum = c.u16(c.r(3)) + c.r(0);
        const Word pick = engine::random::bounded(sum, limit);
        c.set({{3, sum}, {0, limit < 0 ? 0u - pick : pick}, {result, pick}});
    }
};
} // namespace cm::aot::officials_manager

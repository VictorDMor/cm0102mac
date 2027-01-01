#pragma once
#include "native_call.hpp"
#include "news_adapter.hpp"
#include "rng_core_adapter.hpp"

namespace cm::aot::compat {
// Both award publishers use a type-27 item above a 30-club recipient
// buffer. Each advances the same 16-bit sample pool once per story.
struct AwardNews : NativeCall {
    using NativeCall::NativeCall;
    using Word = std::uint32_t;
    guest::Cpu& c = cpu;
    Word item() const { return c.sp() + 0xb0; }
    Word clubs() const { return c.sp() + 0x38; }

    void field(Word index, Word value, Word back) {
        c.set({{3, item()}, {4, index}, {5, value}});
        owned<try_modern_news>(0x102cb4b0, back);
    }

    void variation(Word index, Word saltCell, Word cursorCell, Word refill, Word back) {
        const auto end = c.toc(-0x7b88);
        const auto current = c.u32(cursorCell);
        const auto last = c.u32(end);
        const Word next = current + 2;
        c.set({{4, current}, {0, last}, {3, next}});
        c.compare_logical(0, next, last);
        c.put32(cursorCell, next);
        if (next > last) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(cursorCell, c.r(0));
            auto& s = c.s;
            service<0x1077b770, try_modern_rng_core, rng_core_entries>(
                refill, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
            c.set(0, std::uint16_t(c.r(3)));
            c.put32(saltCell, c.r(0));
        }
        const auto sample = c.u32(cursorCell);
        const Word salt = c.u32(saltCell);
        const Word sum = c.u16(sample) + salt;
        const Word variant = Word(std::int32_t(sum) % 3);
        c.set({{0, sum - variant}, {6, sum}});
        field(index, variant, back);
    }
};
} // namespace cm::aot::compat

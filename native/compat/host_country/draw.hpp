#pragma once
#include "records.hpp"
#include "guest_fpu.hpp"
#include "engine/random/draw.hpp"

namespace cm::aot::host_country {
struct Stream {
    Call& call;
    Cpu& c;
    Word salt, start, end, cursor;

    Stream(Call& owner, unsigned first) : call(owner), c(owner.c), salt(c.toc(-0x7b90)),
        start(c.toc(-0x7b8c)), end(c.toc(-0x7b88)), cursor(c.toc(-0x7b84)) {
        c.set({{first, salt}, {first + 1, start}, {first + 2, end}, {first + 3, cursor}});
    }
    Int next(Word back) const {
        const Word address = c.u32(cursor) + 2;
        c.put32(cursor, address);
        c.set(3, address);
        const auto limit = c.u32(end);
        c.compare_logical(0, address, limit);
        if (address > limit) {
            c.put32(cursor, start);
            c.put32(salt, std::uint16_t(call.invoke(0x1077b770, back)));
        }
        return Int(c.u16(c.u32(cursor)) + c.u32(salt));
    }
};

namespace sampling = cm::engine::random;
inline void draw(State& s, Dispatch* services) {
    Call call(s, services);
    auto& c = call.c;
    Frame frame(c, 0x1049cc40, 0x80, {.first_gpr = 20});
    const Int bound = Int(c.r(3));
    const auto constants = c.toc(-0x473c);
    c.set({{25, constants}, {30, Word(bound)}});
    Stream stream(call, 26);
    c.compare(0, bound, 0);
    if (!bound) return call.finish(frame, 0);
    const Int sample = stream.next(0x1049cc94);
    constexpr Int range = 65535;
    if (!sampling::scaled(bound)) {
        c.compare(0, bound, 0);
        return call.finish(frame, sampling::bounded(sample, bound));
    }

    // The wide draw spills the two biased doubles and the full fctiwz
    // result. Even a negative bound is capped with a signed comparison.
    const auto sp = c.sp();
    const auto asDouble = [&](Word slot, Int value) {
        c.put32(slot + 4, Word(value) ^ 0x80000000u);
        c.put32(slot, 0x43300000);
        return c.f64(slot);
    };
    guest::Fpu fpu(c);
    const auto bias = c.f64(constants + 8);
    const auto scale = fpu.fdiv(fpu.fsub(asDouble(sp + 0x48, bound), bias), c.f64(constants));
    c.set_f(1, scale);
    c.set_f(2, bias);
    const auto fraction = fpu.fsub(asDouble(sp + 0x40, sampling::residue(sample)), bias);
    const auto coarse = fpu.fctiwz(0, fpu.fmul(scale, fraction));
    c.put64(sp + 0x38, coarse);

    // The product wraps *before* division. The next bound has magnitude
    // at most 32768, so the further unrolled draws and recursion are dead.
    const Int product = Int(Word(bound) * 10);
    const Int finer = sampling::correction_limit(bound);
    c.set({{4, Word(product < 0)}, {5, Word(sample / range * range)}, {6, Word(sample < 0)},
           {7, Word(sample)}, {8, c.u16(c.u32(stream.cursor))}, {9, 0x43300000},
           {22, Word(finer)}, {31, Word(coarse)}});
    Int extra = 0;
    if (finer) extra = sampling::bounded(stream.next(0x1049cd80), finer);
    const Int result = Int(Word(coarse) + Word((extra + 5) / 10));
    const Int limit = Int(Word(bound) - 1);
    c.set(4, Word(extra + 5 < 0));
    c.compare(0, result, limit);
    call.finish(frame, Word(std::min(result, limit)));
}
} // namespace cm::aot::host_country

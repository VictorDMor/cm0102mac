#pragma once
#include "record.hpp"
#include "engine/training/workload.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::training::schedule {

// Five signed bytes are sampled before the first scratch write. The
// weight block and the scratch slots can overlap. Each product is
// converted separately, and its low word is reloaded before summing.
inline void workload(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d60e0, services);
    auto& c = call.cpu;
    guest::Fpu fp(c);
    const Record plan{c.r(3)};
    const auto sp = c.sp();
    constexpr Word high = 0x43300000;
    const auto low = [](Word value) { return Word(std::int8_t(value)) ^ 0x80000000u; };
    const auto truncate = [&](unsigned to, unsigned from) {
        // An enabled invalid conversion leaves its destination intact.
        original_fctiwz(s, guest::reg::fpr(to), guest::reg::fpr(from));
        return s.r<8>(guest::reg::fpr(to));
    };

    c.set(6, plan.intensity(c, 0));
    c.set(8, high);
    c.set(5, plan.intensity(c, 1));
    c.set(4, rules::Workload::maximum);
    c.set(0, plan.intensity(c, 2));
    c.set({{7, Word(std::int8_t(c.r(6)))}, {6, Word(std::int8_t(c.r(5)))}});
    c.set(5, plan.intensity(c, 3));
    const auto table = c.toc(weights);
    c.set({{10, table}, {9, low(c.r(7))}, {7, low(c.r(6))}, {6, Word(std::int8_t(c.r(0)))}});
    c.set(0, plan.intensity(c, 4));
    c.set({{6, low(c.r(6))}, {3, Word(std::int8_t(c.r(5)))}});
    c.put32(sp - 4, c.r(9));
    c.set({{3, low(c.r(3))}, {0, Word(std::int8_t(c.r(0)))}});
    c.put32(sp - 8, high);
    c.set(0, low(c.r(0)));

    const auto bias = c.f64(table + 16);
    c.set_f(5, bias);
    c.set_f(0, c.f64(sp - 8));
    c.put32(sp - 0x14, c.r(7));
    c.set_f(1, fp.fsub(c.f(0), bias));
    const auto fitness_weight = c.f64(table);
    c.set_f(2, fitness_weight);
    c.put32(sp - 0x18, high);
    const auto other_weight = c.f64(table + 8);
    c.set_f(3, other_weight);
    c.set_f(0, c.f64(sp - 0x18));
    c.set_f(2, fp.fmul(fitness_weight, c.f(1)));
    c.put32(sp - 0x24, c.r(6));
    c.set_f(1, fp.fsub(c.f(0), bias));
    c.put32(sp - 0x28, high);
    const auto fitness = truncate(4, 2);

    c.set_f(0, c.f64(sp - 0x28));
    c.set_f(2, fp.fmul(other_weight, c.f(1)));
    c.put32(sp - 0x34, c.r(3));
    c.set_f(1, fp.fsub(c.f(0), bias));
    c.put32(sp - 0x38, high);
    const auto tactics = truncate(2, 2);
    c.set_f(0, c.f64(sp - 0x38));
    c.set_f(1, fp.fmul(other_weight, c.f(1)));
    c.put64(sp - 0x10, fitness);
    c.set_f(0, fp.fsub(c.f(0), bias));
    c.put64(sp - 0x20, tactics);
    const auto shooting = truncate(2, 1);

    rules::Workload load{c.u32(sp - 0xc)};
    c.set(5, load.total);
    c.set_f(0, fp.fmul(other_weight, c.f(0)));
    c.set(3, c.u32(sp - 0x1c));
    c.put32(sp - 0x44, c.r(0));
    load.include(c.r(3));
    c.set(5, load.total);
    c.put32(sp - 0x48, high);
    const auto skill = truncate(1, 0);
    c.set_f(0, c.f64(sp - 0x48));
    c.put64(sp - 0x30, shooting);
    c.set_f(0, fp.fsub(c.f(0), bias));
    c.put64(sp - 0x40, skill);
    c.set(3, c.u32(sp - 0x2c));
    c.set_f(0, fp.fmul(other_weight, c.f(0)));
    c.set(0, c.u32(sp - 0x3c));
    load.include(c.r(3));
    load.include(c.r(0));
    c.set(5, load.total);
    const auto goalkeeping = truncate(0, 0);
    c.put64(sp - 0x50, goalkeeping);
    load.include(c.u32(sp - 0x4c));
    c.set({{5, load.total}, {0, Word(load.points())}, {4, Word(load.capped())}, {3, Word(load.value())}});
    c.compare(0, load.points(), rules::Workload::maximum);
    c.finish();
}
} // namespace cm::aot::training::schedule

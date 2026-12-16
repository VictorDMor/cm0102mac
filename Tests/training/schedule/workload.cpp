#include "fixture.hpp"
#include "compat/training/schedule/workload.hpp"
#include <limits>

namespace cm::checks::schedule {
void check_load() {
    constexpr auto run = cm::aot::training::schedule::workload;
    auto initial = input(load);
    guest::Cpu c(*initial);
    const auto set = [&](std::array<int, 5> levels) {
        for (Word i = 0; i != levels.size(); ++i) c.put8(plan + 4 + i, levels[i]);
    };
    const auto standard = [&](std::array<int, 5> levels) {
        set(levels);
        const auto result = suite.compare(*initial, run, {.mutation = true});
        int sum = int(1.3 * levels[0]);
        for (unsigned i = 1; i < levels.size(); ++i) sum += levels[i] / 2;
        require(std::int32_t(result->r<4>(12)) == std::int8_t(std::min(sum, 100)), "per-area truncation or signed cap");
    };
    for (unsigned bits = 0; bits < 1024; ++bits) {
        std::array<int, 5> levels;
        constexpr int choices[]{0, 10, 25, 50};
        for (unsigned i = 0; i < levels.size(); ++i) levels[i] = choices[(bits >> (2 * i)) & 3];
        standard(levels);
    }
    for (int level = -128; level < 128; ++level) {
        standard({level, 0, 0, 0, 0});
        standard({-1, level, level, level, level});
    }
    for (auto n : {98, 99, 100, 101}) standard({0, 50, 50, 50, 2 * (n - 75)});
    standard({-128, -128, -128, -128, -128});
    standard({127, 127, 127, 127, 127});
    suite.compare(*initial, run, {.repeat_unobserved = true});

    // First inexact product at each of the five conversions.
    initial->wr<1>(1308, 1);
    for (unsigned i = 0; i != 5; ++i) {
        std::array<int, 5> levels{};
        levels[i] = 1;
        set(levels);
        suite.compare(*initial, run, {.trap = Trap::inexact});
    }
    initial->wr<1>(1308, 0);
    set({10, -10, 25, -25, 50});
    for (auto cell : {factors, factors + 8, factors + 16}) {
        const auto old = c.f64(cell);
        for (auto v : {std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
                       std::numeric_limits<double>::quiet_NaN(), 1.0e15}) {
            c.put_f64(cell, v);
            suite.compare(*initial, run, {.mutation = true});
            initial->wr<1>(1304, 1);
            suite.compare(*initial, run, {.trap = Trap::invalid});
            initial->wr<1>(1304, 0);
        }
        c.put_f64(cell, old);
    }
    for (auto at : {stack - 8, stack - 0x20, stack - 0x30, stack - 0x40, stack - 0x50}) {
        suite.compare(*initial, run, {.on_write = [at](State& s, Effects& effects, Word address, unsigned) {
            if (at == address && !effects.mutated) {
                effects.mutated = true;
                guest::Cpu(s).put32(at + 4, 0x7fffff85);
            }
        }});
    }
    suite.compare(*initial, run, {.change = [](State& s, Effects& effects, Word address, unsigned) {
        if (address == factors + 16 && !effects.mutated) {
            effects.mutated = true;
            guest::Cpu(s).put_f64(factors + 8, -3.25);
        }
    }});
    c.put32(toc - 0x4c68, stack - 0x20);
    suite.compare(*initial, run, {.mutation = true});
    c.put32(toc - 0x4c68, end - 16);
    suite.compare(*initial, run, {.fault = true});
    c.put32(toc - 0x4c68, factors);
    for (unsigned i = 0; i < 5; ++i) {
        c.set(3, end - 4 - i);
        suite.compare(*initial, run, {.fault = true});
    }
    c.set(3, plan);
    for (Word depth = 0; depth < 80; depth += 4) {
        c.set(1, fixture + depth);
        suite.compare(*initial, run, {.fault = true});
    }
    suite.report(load, 71, {});
}
} // namespace cm::checks::schedule

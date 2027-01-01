#pragma once
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::checks::transfer_rules {
using namespace cm::checks::isolated;
using guest::Cpu;

// The window table, country and continent tables are distinct. Preserve
// all bytes between explicitly initialized fields as input canaries.
inline constexpr Word object = fixture + 0x100, table = fixture + 0x200, windows = fixture + 0x300,
                      today = fixture + 0x400, cells = fixture + 0x500, marked = fixture + 0x800,
                      nations = fixture + 0x1000, continents = fixture + 0x1800, staff = fixture + 0x2000,
                      clubs = fixture + 0x3000, contracts = fixture + 0x4000, missing = 0xf0000000;

inline auto input(Word root, std::mt19937& random) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.memory.map(fixture, 0x9000);
    s.memory.map(stack - 0x800, 0x900);
    s.memory.map(toc - 0x8000, 0x8000);
    s.pc = root;
    s.budget = 100000;
    Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    for (Word i = 0; i < 24; i += 4) c.put32(object + i, random());
    for (Word i = 0; i < 0x280; i += 4) c.put32(stack - 0x200 + i, random());
    c.set({{1, stack}, {2, toc}, {3, object}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x5eb4, table);
    c.put32(toc - 0x7b98, cells);
    c.put32(toc - 0x7520, cells + 4);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x7be0, cells + 8);
    c.put32(toc - 0x7be8, cells + 12);
    c.put32(toc - 0x7b7c, cells + 16);
    c.put32(cells, nations);
    c.put32(cells + 4, continents);
    c.put32(cells + 8, staff);
    c.put32(cells + 12, clubs);
    c.put32(cells + 16, contracts);
    for (Word i = 0; i < 5; ++i) {
        c.put32(nations + 296 * i + 104, i);
        c.put32(nations + 296 * i + 116, continents + 200 * (i % 3));
    }
    return state;
}

inline Change replace(Word trigger, Word field, Word value) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (!effects.mutated && at == trigger) {
            effects.mutated = true;
            Cpu(s).put32(field, value);
        }
    };
}

// Trace every dependency, including the full argument image at repeated
// calls. Exercise a non-returning callee at each distinct continuation.
template <auto Reference> struct Checks : Suite<Reference> {
    using Suite<Reference>::Suite;
    std::map<Word, std::set<Word>> stopped;
    auto runCase(const State& source, Rewrite fn, const Reply& reply = {}) {
        std::vector<unsigned> interrupts;
        const auto record = [&](State& s, Word target, unsigned index) {
            if (stopped[source.pc].insert(Cpu(s).lr()).second) interrupts.push_back(index);
            require(bool(reply), "Unexpected call " + hex_address(target));
            return reply(s, target, index);
        };
        auto out = this->compare(source, fn, {.reply = record, .mutation = true, .repeat_unobserved = true});
        for (auto index : interrupts) this->compare(source, fn, {.reply = reply, .stop_at = index});
        return out;
    }
};
} // namespace cm::checks::transfer_rules

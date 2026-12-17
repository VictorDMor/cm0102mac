#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/fixture_filter/filters.hpp"

namespace cm::aot {
bool fixture_filter_reference(State&, std::uint32_t, bool);
}

namespace cm::checks::fixtures {
using namespace cm::checks::isolated;
namespace owner = cm::aot::fixture_filter;
inline constexpr Word manager = fixture + 0x20, ordinary = fixture + 0x80, record = fixture + 0x101,
                      count = fixture + 0x241, invalid = fixture + 0x10000;
inline constexpr Word friendly = 0x10494d20, daily = 0x104aba30, statistics = 0x104abf40;
inline constexpr std::array daily_slots{toc - 0x7aa8, toc - 0x67bc, toc - 0x6734};
inline constexpr std::array stats_slots{toc - 0x6940, toc - 0x7aa8, toc - 0x6944,
                                        toc - 0x6888, toc - 0x67bc, toc - 0x6734};

inline auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->budget = 10000;
    s->registers.fill(0xa5);
    s->unique.fill(0xb7);
    s->memory.map(fixture, 0x800);
    guest::Cpu c(*s);
    for (unsigned i = 0; i != 32; ++i) c.set(i, 0x8600bb00 + 37 * i);
    c.set({{1, stack}, {2, toc}, {3, manager}, {4, record}});
    c.set_lr(return_sentinel);
    c.put32(manager + 4, ordinary);
    c.put32(ordinary, 72);
    c.put32(record, 72);
    c.put32(count, 536);
    return s;
}

inline void bind(State& s, Word at, Word address) {
    s.memory.map(at, 4);
    guest::Cpu(s).put32(at, address);
}
inline Word cell(unsigned i) {
    return fixture + 0x301 + 5 * i;
}
} // namespace cm::checks::fixtures

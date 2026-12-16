#pragma once
#include "support/isolated_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::checks::copy {
using namespace cm::checks::isolated;
inline constexpr Word entry = 0x10771110, source = fixture + 0x40, destination = fixture + 0x100, end = fixture + 0x200;

inline auto input(Word to, Word from, Word count, bool overflow = false) {
    auto s = std::make_unique<State>();
    s->pc = entry;
    s->registers.fill(0xa5);
    s->unique.fill(0xd7);
    s->wr<1>(guest::reg::xer_so, overflow);
    s->memory.map(fixture, end - fixture);
    guest::Cpu c(*s);
    c.set_lr(return_sentinel);
    c.set({{1, stack}, {2, toc}, {3, to}, {4, from}, {5, count}});
    for (Word i = fixture; i < end; ++i) c.put8(i, i * 73 + 11);
    return s;
}
} // namespace cm::checks::copy

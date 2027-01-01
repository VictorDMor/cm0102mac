#pragma once
#include "records.hpp"
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::staff_records {
// The non-inlined version accepts any signed word, including a bound
// whose tenfold product wraps to zero. The inline calls use byte limits.
inline void draw(State& s, Port* port) {
    constexpr Word entry = 0x10384e50;
    constexpr compat::DrawLayout layout{.cursor = 28, .constants = 29, .divisor = 0x48, .bias = 0x18};
    Call f(s, entry, port);
    auto& c = f.cpu;
    f.save<20>();
    c.set(30, c.r(3));
    f.record(c.r(30));
    c.set(25, c.toc(-0x7b90));
    c.set(26, c.toc(-0x7b8c));
    c.set(27, c.toc(-0x7b88));
    c.set(28, c.toc(-0x7b84));
    c.set(29, c.toc(-0x4d98));
    f.push(0x80);
    f.finish<20>(0x80, Word(compat::PooledDraw<entry, layout>(f).run()));
}
} // namespace cm::aot::staff_records

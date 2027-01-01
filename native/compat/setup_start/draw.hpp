#pragma once
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::setup_start {
inline void drawSetupIndex(State& s, SemanticDependencyDispatch* port) {
    constexpr auto entry = 0x10342c80u;
    constexpr compat::DrawLayout setup{.cursor = 28, .constants = 29, .divisor = 0x18, .bias = 0x10};
    compat::PoolCall call(s, entry, port);
    auto& c = call.cpu;
    call.save<20>();
    c.set(30, c.r(3));
    call.record(c.r(30));
    c.set(25, c.toc(-0x7b90));
    c.set(26, c.toc(-0x7b8c));
    c.set(27, c.toc(-0x7b88));
    c.set(28, c.toc(-0x7b84));
    c.set(29, c.toc(-0x4ee4));
    call.push(0x80);
    call.finish<20>(0x80, std::uint32_t(compat::PooledDraw<entry, setup>(call).run()));
}
} // namespace cm::aot::setup_start

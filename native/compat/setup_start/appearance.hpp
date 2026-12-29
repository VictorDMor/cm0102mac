#pragma once
#include "launch.hpp"

namespace cm::aot::setup_start {
// The shared buffer belongs to SETUP. Callers use its address even when
// the formatter returns a different value.
inline void screenBackground(State& s, Port* port) {
    Launch call(s, 0x10355cf0, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    const auto buffer = call.load(31, -0x4efc);
    call.save_link();
    const auto text = c.toc(-0x4e18) + 0x2660;
    call.allocate_frame(0x40);
    call.invoke<0x10727890>(0x10355d14, {buffer, text});
    call.restore<31>(0x40, buffer);
}

inline void screenColour(State& s, Port* port) {
    Launch call(s, 0x10355d30, port);
    auto& c = call.c;
    const bool ink = call.flag(c.r(3));
    const auto colour = c.u16(c.toc(ink ? -0x7bc8 : -0x7a74));
    c.set(0, colour);
    c.set(3, colour);
    c.finish();
}
} // namespace cm::aot::setup_start

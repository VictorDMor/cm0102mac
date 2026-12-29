#pragma once
#include "compat/stadium/selection.hpp"
#include "semantic_io_checks.hpp"
#include <array>
namespace cm::checks::grounds {
using namespace cm::semantic_io_checks;
namespace owner = cm::aot::stadium;
using owner::Word;
using owner::Int;
using owner::Cpu;
constexpr Word manager = fixture, ground = fixture + 0x100, day = fixture + 0x200;
constexpr Word bookings = fixture + 0x300, indexRows = fixture + 0x600, grounds = fixture + 0x2000;
constexpr Word cells = fixture + 0xe00, pool = fixture + 0xf00, nation = fixture + 0x1200;
constexpr Word home = fixture + 0x1500, away = home + 0x248, city = fixture + 0x1a00;
constexpr Word path = fixture + 0x1c00, errorText = fixture + 0x1d00;

inline auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x3000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x800, 0x900);
    s->pc = entry;
    s->budget = 30000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x8123ee00u + 37 * i);
        c.set_f(i, -7. + i * .5);
    }
    c.set({{1, stack}, {2, toc}, {3, manager}, {4, ground}, {5, day}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x46f0, pool);
    c.put_f64(pool + 0x150, 1.5);
    c.put32(toc - 0x46dc, path);
    c.put32(toc - 0x7bac, cells);
    c.put32(toc - 0x7ba8, errorText);
    for (Word i = 0; i < 4; ++i) c.put32(toc - 0x46ec + i * 4, 0x108b9d6c + i * 8);
    return s;
}
}

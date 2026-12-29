#pragma once
#include "compat/host_country/calendar.hpp"
#include "semantic_io_checks.hpp"

namespace cm::checks::hosts {
using namespace cm::semantic_io_checks;
namespace owner = cm::aot::host_country;
using owner::Word;
using owner::Int;
using owner::Cpu;
constexpr Word manager = fixture, rows = fixture + 0x100, day = fixture + 0xc00;
constexpr Word names = fixture + 0xd00, first = fixture + 0xe00, second = first + 4;
constexpr Word samples = fixture + 0x1000, nations = fixture + 0x2000, cells = fixture + 0x5000;
constexpr Word constants = fixture + 0xd000;

inline auto input(Word entry, Int size = 3) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0xe000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x800, 0x900);
    s->pc = entry;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) {
        c.set(i, 0x8123ee00u + 37 * i);
        c.set_f(i, -7. + i * .5);
    }
    c.set({{1, stack}, {2, toc}, {3, manager}, {4, day}});
    c.set_lr(return_sentinel);
    c.put32(manager, rows);
    c.put16(manager + 4, size);
    c.put32(day, 0x009707d5);
    for (int i = 0x6000; i < 0x7c00; i += 4) {
        c.put32(toc - i, cells + i);
        c.put32(cells + i, i);
    }
    c.put32(toc - 0x4738, names);
    c.put32(toc - 0x473c, constants);
    c.put_f64(constants, 65535.);
    c.put64(constants + 8, 0x4330000080000000ull);
    c.put32(toc - 0x6164, 0x108b9b8c);
    c.put32(toc - 0x7b8c, samples);
    c.put32(cells + 0x7b90, 5);
    c.put32(cells + 0x7b88, samples + 128);
    c.put32(cells + 0x7b84, samples);
    for (Word i = 0; i <= 64; ++i) c.put16(samples + i * 2, 1213 * i);
    return s;
}
}

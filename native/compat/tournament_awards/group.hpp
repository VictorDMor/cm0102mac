#pragma once
#include "compat/domestic_awards/constructor.hpp"

namespace cm::aot::tournament_awards {
using domestic_awards::Group;
using domestic_awards::Int;
using domestic_awards::Port;
using domestic_awards::Word;

struct Tournament {
    Word entry;
    Int table;
    Word id, kind;
};
inline constexpr Tournament worldCup{0x1044c7d0, -0x61ac, 0, 4};
inline constexpr Tournament europe{0x105e4dc0, -0x5e4c, 2, 2};
inline constexpr Tournament legacy{0x106b2d30, -0x5d9c, 1, 4};

// These three groups have no associated nation. Like the national
// groups they try to read the archive before building a new list. The
// caller's receiver slot is shared with the base and virtual calls.
template<const Tournament& tournament> void construct(State& s, Port* port) {
    domestic_awards::Constructor f(s, tournament.entry, port);
    auto& c = f.c;
    constexpr bool old = tournament.id == legacy.id;
    constexpr Word bytes = 0x40, start = tournament.entry;
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(4));
    f.push(bytes);
    c.put32(c.sp() + 0x58, c.r(3));
    f.object(bytes);
    f.owned<try_modern_nation_awards>(0x10444390, start + 0x20);
    c.set(old ? 6 : 5, c.toc(tournament.table));
    c.set(old ? 5 : 4, 0);
    const Group current = f.object(bytes);
    if constexpr (old) c.set(4, tournament.id);
    c.compare_logical(0, c.r(31), 0);
    c.set(0, tournament.kind);
    c.put32(current.table(), c.r(old ? 6 : 5));
    c.put32(f.object(bytes).nation(), 0);
    c.put32(f.object(bytes).id(), tournament.id);
    c.put8(f.object(bytes).active(), tournament.kind);
    bool loaded = false;
    constexpr Word loadReturn = start + (old ? 0x64 : 0x60);
    if (c.r(31)) {
        f.object(bytes);
        c.set(4, c.r(31));
        f.owned<try_modern_nation_awards>(0x10446b00, loadReturn);
        c.set(0, Word(std::int8_t(c.r(3))));
        f.record(c.r(0));
        loaded = c.r(0);
    }
    if (!loaded) {
        f.object(bytes);
        c.set(4, c.r(31));
        c.set(12, c.u32(c.r(3)));
        c.set(12, c.u32(c.r(12) + 8));
        f.external(0x10781320, loadReturn + 0x24);
        c.set(2, c.u32(c.sp() + 20));
    }
    f.object(bytes);
    f.restore<31>(bytes);
}
} // namespace cm::aot::tournament_awards

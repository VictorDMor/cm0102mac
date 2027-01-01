#pragma once
#include "compat/runtime/native_call.hpp"
#include "date_adapter.hpp"
#include "tactics_adapter.hpp"
#include "team_award_adapter.hpp"

namespace cm::aot::team_award {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;
using Port = SemanticDependencyDispatch;
using Call = compat::NativeCall;

struct Team {
    static constexpr Word period = 0x28, positions = 0x2a, players = 0x54, stride = 28, capacity = 20,
                          from = 0x284, to = 0x28c, count = 0x294, bench = 0x298,
                          head = 0x29c, tail = 0x2a0, shape = 0x2a4;
    static_assert(players + stride * capacity == from);
    Word base;
    Word player(Word i) const { return base + players + stride * i; }
    Word mask(Word i) const { return base + positions + 2 * i; }
};

struct Method : Call {
    using Call::Call;
    Cpu& c = cpu;
    const Team team{c.r(3)};
};

// An empty place keeps its squad number and three bytes of padding.
// The other five fields use -1. The score comes from the data segment.
inline void clearPlayers(Method& f, unsigned baseReg, unsigned strideReg, unsigned indexReg) {
    auto& c = f.c;
    for (Word i = 0; i < Team::capacity; ++i) {
        if (i % 5 == 0) c.set({{baseReg, f.team.base + Team::stride * i}, {0, Word(-1)}});
        const Word row = f.team.player(i);
        c.put32(row, Word(-1));
        if (i % 5 == 0) c.set({{strideReg, (i + 5) * Team::stride}, {indexReg, i + 5}});
        for (Word field : {4, 8, 12, 16}) c.put32(row + field, Word(-1));
        c.put_f32(row + 24, c.f(0));
    }
    c.compare(0, Team::capacity, 20);
    c.set(0, 0);
    c.put8(f.team.base + Team::count, 0);
}

inline void clear(State& s, Port* port) {
    Method f(s, 0x1044b160, port);
    auto& c = f.c;
    c.set({{4, c.toc(-0x4a00)}, {6, 0}, {5, 0}});
    c.set_f(0, c.f32(c.r(4)));
    clearPlayers(f, 4, 5, 6);
    c.finish();
}

// The selection masks are not pitch coordinates. Two centre backs
// can fill identical slots but are drawn on opposite sides of centre.
struct Formation {
    std::array<Word, 11> required, display;
    Word continuation;
};
constexpr Formation layouts[]{
    {{1, 0x804, 0x84, 0x204, 0x204, 0x210, 0x810, 0x210, 0x240, 0x240, 0x90},
     {1, 0x804, 0x84, 0x104, 0x404, 0x110, 0x810, 0x410, 0x140, 0x440, 0x90}, 0x1044bd14},
    {{1, 0x804, 0x84, 0x204, 0x204, 0x90, 0x210, 0x810, 0xc0, 0x240, 0x840},
     {1, 0x804, 0x84, 0x104, 0x404, 0x110, 0x210, 0x410, 0x140, 0x240, 0x440}, 0x1044bee8},
    {{1, 0x808, 0x88, 0x204, 0x204, 0x2, 0x210, 0x210, 0x240, 0x240, 0x210},
     {1, 0x808, 0x88, 0x104, 0x404, 0x202, 0x410, 0x210, 0x140, 0x440, 0x110}, 0x1044be00},
    {{1, 0x804, 0x84, 0x2, 0x204, 0x208, 0x90, 0x810, 0x220, 0x240, 0x840},
     {1, 0x804, 0x84, 0x202, 0x204, 0x208, 0x90, 0x810, 0x220, 0x140, 0x440}, 0x1044bfc8}
};
constexpr Word reserves[]{1, 0x40, 0x4, 0x10, 0x40, 0x4, 0x10, 0x40, 0x4};

inline Word formation(Cpu& c, Word raw) {
    const int shape = std::int8_t(raw);
    c.set(0, Word(shape));
    c.compare(0, shape, shape == 0 ? 0 : shape == 2 ? 2 : 1);
    return raw < 3 ? raw : 3;
}

inline void setPositions(State& s, Port* port) {
    Method f(s, 0x1044b220, port);
    auto& c = f.c;
    c.set(4, c.u8(f.team.base + Team::shape));
    const Word shape = formation(c, c.r(4));
    switch (shape) {
    case 0: c.set({{6, 0x210}, {7, 0x204}, {8, 0x84}}); break;
    case 1: c.set({{6, 0x810}, {7, 0x210}, {8, 0x90}, {9, 0x204}}); break;
    case 2: c.set({{6, 0x204}, {7, 0x88}}); break;
    default: c.set({{6, 0x810}, {7, 0x90}, {8, 0x208}, {9, 0x204}, {10, 2}}); break;
    }
    Word i = 0;
    for (Word mask : layouts[shape].required) c.put16(f.team.mask(i++), mask);
    c.set({{0, 0x10}, {4, 4}, {5, 0x40}});
    for (Word mask : reserves) c.put16(f.team.mask(i++), mask);
    c.finish();
}

inline void showFormation(State& s, Port* port) {
    Method f(s, 0x1044bce0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(4));
    f.push(0x40);
    c.set(3, c.u8(f.team.base + Team::shape));
    const auto& layout = layouts[formation(c, c.r(3))];
    for (Word i = 0; i < layout.display.size(); ++i) {
        c.set({{3, c.r(31)}, {4, i}, {5, layout.display[i]}, {6, 0}});
        f.owned<try_modern_tactics>(0x10111310, layout.continuation + 20 * i);
    }
    f.restore<31>(0x40);
}

inline void broaden(State& s, Port* port) {
    Call f(s, 0x1044b0e0, port);
    auto& c = f.cpu;
    const auto at = c.r(4);
    const auto test = [&](Word mask) {
        c.set(0, c.r(3) & mask);
        f.record(c.r(0));
        return c.r(0) != 0;
    };
    const auto extend = [&](Word bit, Word extra, Word side = 0) {
        c.set(3, Word(c.i16(at)));
        if (test(bit) && (!side || test(side))) {
            c.set(0, c.r(3) | extra);
            c.put16(at, c.r(0));
        }
    };
    extend(2, 4);             // sweepers can defend
    extend(8, 16);            // defensive midfielders
    extend(32, 16);           // attacking midfielders
    extend(64, 0x200, 0x80);  // wide forwards can play centrally
    extend(64, 0x200, 0x800);
    c.finish();
}

inline void copyDate(Cpu& c, Word dest, Word source) {
    c.set(0, c.u16(source + 2));
    c.put16(dest + 2, c.r(0));
    c.set(0, Word(c.i16(source)));
    c.put16(dest, c.r(0));
    c.set(0, c.u8(source + 4));
    c.put8(dest + 4, c.r(0));
}

inline void setDates(State& s, Port* port) {
    Method f(s, 0x1044b3d0, port);
    auto& c = f.c;
    copyDate(c, f.team.base + Team::from, c.r(4));
    copyDate(c, f.team.base + Team::to, c.r(5));
    copyDate(c, f.team.base + 0x20, c.r(6));
    c.finish();
}

inline void setYears(State& s, Port* port) {
    Method f(s, 0x1044b420, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    c.set({{31, c.r(4)}, {4, Word(-1)}});
    f.spill(30);
    c.set(30, f.team.base);
    f.push(0x50);
    c.set(0, c.r(31) - c.i8(f.team.base + Team::period));
    c.set({{3, c.sp() + 0x40}, {5, std::uint16_t(c.r(0))}});
    f.owned<try_modern_date>(0x107156b0, 0x1044b458);
    c.set({{5, c.r(31)}, {3, c.sp() + 0x38}, {4, Word(-1)}});
    copyDate(c, f.team.base + Team::from, c.sp() + 0x40);
    f.owned<try_modern_date>(0x107156b0, 0x1044b480);
    copyDate(c, f.team.base + Team::to, c.sp() + 0x38);
    f.restore<30>(0x50);
}
} // namespace cm::aot::team_award

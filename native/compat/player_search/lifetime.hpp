#pragma once
#include "search.hpp"

namespace cm::aot::player_search {
// Stored scout assignments own a result buffer and a separate record
// list. The remaining fields live inside the manager's array element.
struct Assignment {
    Word base;
    Word scout() const { return base; }
    Word slot() const { return base + 4; }
    Word scope() const { return base + 13; }
    Word name() const { return base + 0x73; }
    Word password() const { return base + 0x13c; }
    Word history() const { return base + 0x174; }
    Word identity() const { return base + 0x178; }
    Word person() const { return base + 0x184; }
    Word birth() const { return base + 0x188; }
    Word club() const { return base + 0x194; }
    Word nation() const { return base + 0x190; }
    Word region() const { return base + 0x198; }
    Word competition() const { return base + 0x19c; }
    Word regional() const { return base + 0x1a0; }
    Word special() const { return base + 0x1a1; }
    Word results() const { return base + 0x1f4; }
    Word capacity() const { return base + 0x1f8; }
    Word count() const { return base + 0x1fc; }
};

inline void construct(State& s, Port* port) {
    Search f(s, 0x102eb700, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.push(0x50);
    const Word saved = c.sp() + 0x68, date = c.sp() + 0x38;
    c.put32(saved, c.r(3));
    // The saved pointer is also visible to callers and embedded
    // constructors. Resolve the destination again before each field.
    const auto owner = [&](unsigned reg) { return f.keep(reg, c.u32(saved)); };
    constexpr Word dates[]{0x188, 0x1a8, 0x1b0, 0x1bc, 0x1c4};
    for (Word i = 0; i < std::size(dates); ++i)
        f.invoke<0x10715880>(0x102eb720 + 12 * i, {owner(3) + dates[i]});
    f.invoke<0x103172f0>(0x102eb75c, {owner(3) + 0x200});
    f.invoke<0x10334270>(0x102eb768, {owner(3) + 0x29c});

    const Assignment assignment{owner(4)};
    constexpr Word none = Word(-1), initial = 0x24a9e;
    c.set({{0, none}, {3, 0x20000}, {12, 1}});
    c.put32(assignment.scout(), none);
    c.set({{31, initial}, {11, 4}, {10, 0}});
    const Assignment slot{owner(5)};
    c.set(3, date);
    const Word defaultCell = f.load(8, -0x7450);
    c.set(4, 27);
    c.put8(slot.slot(), none);
    c.set({{5, 4}, {6, 1969}, {7, none}});
    c.put32(owner(9) + 8, initial);
    c.put8(owner(9) + 12, 1);
    c.put8(owner(9) + 13, 4);
    for (Word offset : {14, 0x73, 0x13c}) c.put8(owner(9) + offset, 0);
    const Word value = f.keep(9, c.u32(defaultCell));
    c.put32(owner(8) + 0x170, value);
    c.put32(owner(8) + 0x184, none);
    c.put32(owner(8) + 0x190, none);
    c.put8(owner(8) + 0x198, none);
    c.put32(owner(8) + 0x194, none);
    c.put32(owner(8) + 0x19c, none);
    c.put8(owner(8) + 0x1a0, 0);
    c.put8(owner(8) + 0x1a1, 0);
    c.put32(owner(8) + 0x1a4, none);
    f.invoke<0x107156f0>(0x102eb828);

    const Word year = f.keep(5, c.u16(date + 2));
    c.set(4, 0);
    const Word first = owner(3);
    c.set(0, 1);
    c.put16(first + 0x1aa, year);
    const Word day = f.keep(5, c.i16(date));
    c.put16(owner(3) + 0x1a8, day);
    const Word leap = f.keep(5, c.u8(date + 4));
    c.put8(owner(3) + 0x1ac, leap);
    c.put8(owner(3) + 0x1b8, 0);
    for (Word offset : {0x1f4, 0x1f8, 0x1fc}) c.put32(owner(3) + offset, 0);
    c.put8(owner(3) + 0x2ac, 1);
    c.put8(owner(3) + 0x2ad, 0);
    c.put8(owner(3) + 0x2ae, 0);
    c.put32(owner(3) + 0x174, 0);
    f.restore<31>(0x50, c.u32(saved));
}

template<Word entry> void deleteElement(State& s, Port* port) {
    Search f(s, entry, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word self = f.keep(31, c.r(3));
    f.record(self);
    f.push(0x40);
    if (self) {
        const Int mode = f.keep(0, std::int16_t(c.r(4)));
        f.record(mode);
        if (mode > 0) f.invoke<0x107735a0>(entry + 0x24);
    }
    f.restore<31>(0x40, self);
}

template<bool history> void dispose(State& s, Port* port) {
    Search f(s, history ? 0x102fe360 : 0x102eb930, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word mode = f.keep(31, c.r(4));
    f.spill(30);
    const Assignment assignment{f.keep(30, c.r(3))};
    f.record(assignment.base);
    f.push(0x40);
    if (assignment.base) {
        if constexpr (history) {
            f.load(3, -0x6324);
            c.set(4, assignment.base);
            f.invoke<0x10738e60>(0x102fe38c);
        } else {
            if (f.present(f.keep(3, c.u32(assignment.results())))) {
                f.invoke<0x10775170>(0x102eb960);
                c.put32(assignment.results(), f.keep(0, 0));
            }
            if (f.present(f.keep(3, c.u32(assignment.history())))) {
                c.set(4, 1);
                f.invoke<0x102fe360>(0x102eb97c);
                c.put32(assignment.history(), f.keep(0, 0));
            }
        }
        const Int release = f.keep(0, std::int16_t(mode));
        f.record(release);
        if (release > 0) f.invoke<0x107735a0>(history ? 0x102fe39c : 0x102eb994, {assignment.base});
    }
    f.restore<30>(0x40, assignment.base);
}
} // namespace cm::aot::player_search

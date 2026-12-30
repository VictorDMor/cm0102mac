#pragma once
#include "launch.hpp"

namespace cm::aot::setup_start {
struct LeagueNation {
    Word at;
    static constexpr Word playable = 2, background = 1, lower = 4;
    Word flags(guest::Cpu& c) const { return c.u8(at + 0x120); }
    void set(guest::Cpu& c, Word value) const { c.put8(at + 0x120, value); }
    Word name() const { return at + 0xae; }
};

struct LeagueCall : Launch {
    using Launch::Launch;
    static constexpr Word rows = 34, stride = 0x4c;
    Word descriptors{}, active{}, locked{}, text{};
    Word display() const {
        const Word index = Word(c.i16(manager.base + 0x2c58));
        return c.u32(manager.base + 0x24 + index * 0x2c0);
    }
    bool test(Word bits) {
        record(bits);
        return bits != 0;
    }
    void ctr(Word value) { c.s.wr<4>(guest::reg::ctr, value); }
    // The original divides the signed free MB by seven, replacing zero
    // with one. Preserve the carry from the compiler's arithmetic shift.
    Word capacity(Word back, unsigned reg) {
        const auto mb = std::int32_t(invoke<0x1073b0b0>(back));
        const Word product = high(0x92492493, Word(mb)) + Word(mb);
        carry(product, 2);
        const auto limit = Word(mb / 7);
        return keep(reg, test(limit) ? limit : 1);
    }
};

inline void openNextScreen(State& s, Port* port) {
    Launch call(s, 0x10337360, port);
    auto& c = call.c;
    call.save<32>();
    const Word manager = c.toc(-0x7bb0);
    call.save_link();
    const Word screen = c.toc(-0x4e50);
    call.allocate_frame(0x40);
    const auto result = call.invoke<0x1073e4b0>(0x10337388, {manager, screen, c.toc(-0x4e54), 0, 0, 0});
    call.flag(result);
    call.restore<32>(0x40);
}

// Check the last sixteen slots in reverse, stopping at the first active
// record whose linked object refers to the requested nation.
inline void nationInUse(State& s, Port* port) {
    Launch call(s, 0x10341730, port);
    auto& c = call.c;
    const Word nation = c.r(3);
    const auto count = c.toc(-0x7be4), table = c.toc(-0x7be0);
    const auto last = call.keep(4, c.u32(count) - 1), base = call.keep(5, c.u32(table));
    for (Word i = 0;; ++i) {
        c.set(7, i);
        c.compare(0, std::int32_t(i), 16);
        if (i == 16) {
            c.set(0, i);
            c.set(3, 0);
            break;
        }
        const auto row = call.keep(6, base + (last - i) * 0x70);
        if (!call.flag(c.u8(row + 0x6b))) continue;
        const auto link = call.keep(6, c.u32(row + 0x24));
        if (!call.present(link)) continue;
        const auto owner = c.u32(link + 0x2c);
        c.compare_logical(0, owner, nation);
        if (owner == nation) {
            c.set(0, owner);
            c.set(3, 1);
            break;
        }
    }
    c.finish();
}
} // namespace cm::aot::setup_start

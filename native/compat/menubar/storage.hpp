#pragma once
#include "menu.hpp"

namespace cm::aot::menubar {
struct Sessions {
    static constexpr Word count = 16, bytes = 252;
    static constexpr int table = -0x5158, release = -0x63ec;
};

// The last sixteen IDs, immediately below the staff count, are reserved
// for human managers. Some callers supply a staff pointer explicitly.
inline void session(State& s, Port* port) {
    Menu f(s, 0x102aa3d0, port);
    auto& c = f.c;
    const bool supplied = f.present(c.r(3));
    const Word directory = f.load(4, -0x7bb0);
    if (!supplied) {
        const Word index = f.keep(0, c.i16(directory + 0x2c58));
        c.set(3, directory + f.keep(0, index * 704));
        c.set(3, c.u32(c.r(3) + 4));
    }
    if (f.present(c.r(3))) {
        const Word limit = f.load(4, -0x7be4);
        const Word id = f.keep(0, c.u32(c.r(3)));
        const Word delta = f.keep(3, id - f.keep(3, c.u32(limit)));
        const Int slot = f.keep(0, delta + Sessions::count);
        s.wr<1>(guest::reg::xer_ca, Word(slot) < delta);
        f.record(slot);
        if (slot >= 0) {
            c.compare(0, slot, Sessions::count);
            if (slot < Int(Sessions::count)) {
                const Word offset = f.keep(0, slot * Sessions::bytes);
                return f.result(f.load(3, Sessions::table) + offset);
            }
        }
    }
    f.result(0);
}

inline void openChat(State& s, Port* port) {
    Menu f(s, 0x102aa430, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const auto directory = f.load(31, -0x7bb0);
    c.set(6, 0);
    f.save_link();
    c.set(7, 0);
    f.load(4, -0x515c);
    c.set(3, directory);
    f.allocate_frame(64);
    c.set(8, 0);
    f.load(5, -0x5160);
    if (f.flag(f.invoke<0x1073e4b0>(0x102aa460))) f.invoke<0x1073f1e0>(0x102aa47c, {directory, 0, 0, 0});
    f.restore<31>(64);
}

inline void compareRegions(State& s, Port* port) {
    Menu f(s, 0x102aac10, port);
    auto& c = f.c;
    f.save<32>();
    const Word left = c.r(3);
    f.present(left);
    f.push(64);
    if (!left) c.set(3, 1);
    else if (!f.present(c.r(4))) c.set(3, -1);
    else {
        const Int a = std::int8_t(f.keep(3, c.u8(left)));
        c.set(5, 1);
        const Int b = std::int8_t(f.keep(0, c.u8(c.r(4))));
        c.set({{6, 0}, {3, Word(a)}});
        const Word table = f.load(4, -0x7520);
        c.set({{0, Word(b)}, {3, Word(a * 200)}});
        const Word base = f.keep(7, c.u32(table));
        c.set(4, b * 200);
        c.set({{3, c.r(3) + 16}, {4, c.r(4) + 16}});
        f.invoke<0x107465f0>(0x102aac70, {base + c.r(3), base + c.r(4)});
    }
    f.restore<32>(64);
}

inline void disposeSessions(State& s, Port* port) {
    Menu f(s, 0x102aace0, port);
    f.save<32>();
    f.load(3, Sessions::table);
    f.save_link();
    f.c.set(5, Sessions::bytes);
    f.load(4, Sessions::release);
    f.c.set(6, Sessions::count);
    f.allocate_frame(64);
    f.invoke<0x10773420>(0x102aad00);
    f.restore<32>(64);
}

inline void releaseSession(State& s, Port* port) {
    Menu f(s, 0x102aad10, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word self = f.keep(31, c.r(3));
    f.record(self);
    f.push(64);
    if (self) {
        const Int mode = f.keep(0, std::int16_t(c.r(4)));
        f.record(mode);
        if (mode > 0) f.invoke<0x107735a0>(0x102aad34);
    }
    f.restore<31>(64, self);
}

inline void startSession(State& s, Port* port) {
    Menu f(s, 0x102aad50, port);
    auto& c = f.c;
    const Word self = c.r(3);
    c.set({{5, 0}, {4, Word(-1)}});
    c.put8(self, 0);
    c.set(0, 1);
    c.put32(self + 4, 0);
    c.put8(self + 8, 0);
    c.put32(self + 12, 0);
    c.put16(self + 16, -1);
    c.put8(self + 18, 0);
    c.put16(self + 218, -1);
    c.put8(self + 220, 1);
    c.put16(self + 222, -1);
    c.put8(self + 224, 0);
    for (Word offset : {228, 232, 236, 240}) c.put32(self + offset, 0);
    c.put8(self + 244, 0);
    c.put8(self + 245, 0);
    c.put32(self + 248, 0);
    c.finish();
}
} // namespace cm::aot::menubar

#pragma once
#include "transport.hpp"

namespace cm::aot::tcpip {
// Three guest netbuf records hold the address, options and payload.
// Input uses maximum lengths, output uses actual lengths.
struct UnitData {
    Word base;
    Word address() const { return base; }
    Word options() const { return base + 12; }
    Word payload() const { return base + 24; }
};
inline void sendDatagram(State& s, Port* port) {
    Call f(s, 0x10745960, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word size = f.keep(31, c.r(5));
    f.spill(30);
    const Word bytes = f.keep(30, c.r(4));
    f.record(bytes);
    f.spill(29);
    const Transport t{f.keep(29, c.r(3))};
    f.push(128);
    if (!bytes) return f.restore<29>(128, 0);
    c.compare(0, Int(size), 0);
    if (Int(size) <= 0) return f.restore<29>(128, 0);
    const Word addresses = c.r(7), index = Word(std::int16_t(c.r(9)));
    const Word host = f.present(addresses) ? c.u32(addresses + 4 * index) : 0xffffffff;
    const Word address = f.local(0x38);
    f.platform(0x107808b8, 0x107459c0, {address, c.r(6), host});
    const UnitData data{f.local(0x48)};
    c.put32(data.address() + 8, address);
    c.put32(data.address() + 4, 16);
    c.put32(data.options() + 4, 0);
    c.put32(data.options() + 8, 0);
    c.put32(data.payload() + 4, size);
    c.put32(data.payload() + 8, bytes);
    const auto status = f.platform(0x107808d0, 0x107459f4, {c.u32(t.datagram()), data.base, 16});
    f.restore<29>(128, f.failed(status) ? 0 : size);
}
inline void receiveDatagram(State& s, Port* port) {
    Call f(s, 0x10745a30, port);
    auto& c = f.c;
    const Transport t{c.r(3)};
    const Word bytes = c.r(4), size = c.r(5);
    f.save<32>();
    f.spill(31);
    c.set(7, 0);
    c.compare_logical(0, bytes, 0);
    f.spill(30);
    const Word sender = f.keep(30, c.r(6)), index = f.keep(31, c.r(8));
    f.push(128);
    const Word flags = f.local(0x38), address = f.local(0x3c);
    c.put32(flags, 0);
    if (!bytes) return f.restore<30>(128, 0);
    c.compare(0, Int(size), 0);
    if (Int(size) <= 0 || !f.present(sender)) return f.restore<30>(128, 0);
    const UnitData data{f.local(0x4c)};
    c.put32(data.payload() + 8, bytes);
    c.put32(data.payload(), size);
    c.put32(address + 4, 0);
    c.put32(data.address() + 8, address);
    c.put32(data.address(), 16);
    c.put32(data.options() + 8, 0);
    c.put32(data.options(), 0);
    const auto status = f.platform(0x107811e8, 0x10745aa8, {c.u32(t.datagram()), data.base, flags, address});
    if (f.failed(status)) return f.restore<30>(128, 0);
    c.put32(sender, c.u32(address + 4));
    c.put16(index, 0);
    f.restore<30>(128, c.u32(data.payload() + 4));
}
inline void allowAddress(State& s, Port* port) {
    Call f(s, 0x10745af0, port);
    f.c.set(3, 1);
    f.c.finish();
}
inline void listInterfaces(State& s, Port* port) {
    Call f(s, 0x10745b00, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word count = f.keep(31, c.r(5));
    f.spill(30);
    const Word rows = f.keep(30, c.r(4));
    f.push(0x270);
    const Word info = f.local(0x38);
    c.put16(count, 0);
    for (;;) {
        const Word status = f.platform(0x107810f8, 0x10745b34, {info, Word(c.i16(count))});
        if (f.failed(status)) break;
        c.put32(rows + 8 * Word(c.i16(count)), c.u32(info));
        const Word row = rows + 8 * Word(c.i16(count));
        const Word address = f.keep(5, c.u32(info)), mask = c.u32(info + 4);
        c.put32(row + 4, address & mask);
        c.put16(count, c.u16(count) + 1);
    }
    f.restore<30>(0x270);
}
inline void parseAddress(State& s, Port* port) {
    Call f(s, 0x10745d50, port);
    f.save<32>();
    f.push(64);
    f.platform(0x10781260, 0x10745d64, {f.c.r(5)});
    f.restore<32>(64);
}
inline void printAddress(State& s, Port* port) {
    Call f(s, 0x10745d80, port);
    f.save<32>();
    f.push(64);
    f.platform(0x10781110, 0x10745d98, {f.c.u32(f.c.r(4)), f.c.r(5)});
    f.restore<32>(64);
}
} // namespace cm::aot::tcpip

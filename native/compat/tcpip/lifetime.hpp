#pragma once
#include "transport.hpp"

namespace cm::aot::tcpip {
inline void construct(State& s, Port* port) {
    Call f(s, 0x10744fc0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word pool = f.keep(31, c.toc(-0x3e50));
    f.spill(30);
    const Word message = f.keep(30, c.toc(-0x7ba8));
    f.spill(29);
    const Transport t{f.keep(29, c.r(3))};
    f.push(112);
    c.put8(t.active(), 0);
    c.put16(t.capacity(), c.r(4));
    c.put32(t.listener(), 0);
    c.put32(t.datagram(), 0);
    c.set(3, 4 * Word(c.i16(t.capacity())));
    f.service<0x107735f0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
        0x10745004, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
        s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    const Word table = c.r(3);
    c.compare_logical(0, table, 0);
    c.put32(t.slots(), table);
    if (!table) {
        compat::source_alert(f, pool, message, {48, 64, 56, 0x10745028}, {0, 10, 23});
        c.put8(c.toc(-0x7bac), 0);
    }
    // The original still enters this loop if the allocation alert returns.
    c.set(4, 0);
    for (Word i = 0;; ++i) {
        const Int size = c.i16(t.capacity());
        c.compare(0, Int(i), size);
        if (Int(i) >= size) {
            c.set({{5, i * 4}, {6, i}});
            break;
        }
        c.put32(c.u32(t.slots()) + 4 * i, 0);
    }
    f.restore<29>(112, t.base);
}

inline void disposeEndpoint(State& s, Port* port) {
    Call f(s, 0x10745d00, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word slot = f.keep(31, c.r(4));
    f.push(64);
    f.platform(0x10780870, 0x10745d1c, {c.u32(slot)});
    f.platform(0x10780888, 0x10745d28, {c.u32(slot)});
    c.put32(slot, 0);
    f.restore<31>(64);
}

inline void closePeer(State& s, Port* port) {
    Call f(s, 0x107451a0, port);
    auto& c = f.c;
    const Transport t{c.r(3)};
    const Word index = Word(std::int16_t(c.r(4)));
    f.save<32>();
    f.push(64);
    const Word slots = f.keep(5, c.u32(t.slots()));
    if (f.present(slots)) {
        const Word slot = f.keep(4, slots + 4 * index);
        if (f.present(c.u32(slot))) f.release(t, slot, 0x107451d4);
    }
    f.restore<32>(64);
}
inline void closeListener(State& s, Port* port) {
    Call f(s, 0x107451f0, port);
    const Transport t{f.c.r(3)};
    f.save<32>();
    f.push(64);
    if (f.present(f.c.u32(t.listener()))) f.release(t, t.listener(), 0x10745210);
    f.restore<32>(64);
}
inline void closeDiscovery(State& s, Port* port) {
    Call f(s, 0x10745930, port);
    const Transport t{f.c.r(3)};
    f.save<32>();
    f.push(64);
    // Unlike the listener, a zero datagram endpoint also goes through unbind.
    f.release(t, t.datagram(), 0x10745944);
    f.restore<32>(64);
}
inline void shutdown(State& s, Port* port) {
    Call f(s, 0x10745110, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.spill(30);
    const Transport t{f.keep(30, c.r(3))};
    f.push(64);
    const auto active = c.i8(t.active());
    f.record(Word(active));
    if (active) {
        for (Word i = 0;; ++i) {
            c.set(31, i);
            const Int count = c.i16(t.capacity());
            c.compare(0, Int(i), count);
            if (Int(i) >= count) break;
            f.invoke(0x107451a0, 0x1074514c, {t.base, i});
        }
        f.invoke(0x107451f0, 0x10745168, {t.base});
        f.invoke(0x10745930, 0x10745170, {t.base});
        f.platform(0x107808e8, 0x10745178, {c.u32(t.context())});
        c.put8(t.active(), 0);
        c.put32(t.context(), 0);
    }
    f.restore<30>(64);
}
} // namespace cm::aot::tcpip

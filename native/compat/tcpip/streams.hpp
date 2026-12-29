#pragma once
#include "transport.hpp"

namespace cm::aot::tcpip {
struct Stream : Call {
    using Call::Call;
    Word lost(Transport t, Word offset, Word back) {
        // An import can already have closed the connection or the table.
        const Word table = c.u32(t.slots());
        if (present(table)) {
            const Word slot = keep(4, table + offset);
            if (present(c.u32(slot))) release(t, slot, back);
        }
        return disconnected;
    }
    Word send(Transport t, Word offset, Word source, Word length) {
        for (Word sent = 0;;) {
            const Word handle = c.u32(c.u32(t.slots()) + offset);
            const Word count = platform(0x107808a0, 0x107456e4, {handle, source + sent, length - sent, 0});
            c.compare(0, Int(count), 0);
            if (!count) return 0;
            if (Int(count) < 0) return lost(t, offset, 0x107456c4);
            sent += count;
            c.compare(0, Int(sent), Int(length));
            if (Int(sent) >= Int(length)) return length;
            c.set(30, sent);
        }
    }
    Word receive(Transport t, Word offset, Word handle, Word destination, Word capacity) {
        platform(0x107811a0, 0x1074577c, {handle});
        const Word count = keep(30, platform(0x10781200, 0x10745794, {handle, destination, capacity, 0}));
        platform(0x10781218, 0x107457a8, {handle});
        c.compare(0, Int(count), noData);
        if (Int(count) == noData) return 0;
        c.compare(0, Int(count), 0);
        return Int(count) < 0 ? lost(t, offset, 0x107457e8) : count;
    }
    Word transfer(Transport t, Word index, Word bytes, Word size, bool reading) {
        const Word table = c.u32(t.slots());
        if (!present(table)) return disconnected;
        const Word offset = keep(31, 4 * Word(std::int16_t(index)));
        const Word handle = c.u32(table + offset);
        if (reading) c.set(30, handle);
        if (!present(handle) || !present(bytes)) return invalid;
        c.compare(0, Int(size), 0);
        if (Int(size) <= 0) return invalid;
        return reading ? receive(t, offset, handle, bytes, size) : send(t, offset, bytes, size);
    }
    void run(bool reading) {
        save<27>();
        const Transport t{keep(27, c.r(3))};
        const Word index = c.r(4), bytes = keep(28, c.r(5)), size = keep(29, c.r(6));
        if (!reading) c.set(30, 0);
        push(80);
        finish<27>(80, transfer(t, index, bytes, size, reading));
    }
};
inline void sendStream(State& s, Port* port) {
    Stream(s, 0x10745610, port).run(false);
}
inline void receiveStream(State& s, Port* port) {
    Stream(s, 0x10745710, port).run(true);
}
} // namespace cm::aot::tcpip

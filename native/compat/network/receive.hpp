#pragma once
#include "discovery.hpp"

namespace cm::aot::network {
struct Receiver : Discovery {
    using Discovery::Discovery;

    void disconnect(Session session, Word i, Int status, Word back) {
        c.compare(0, status, -1);
        if (status != -1) {
            c.compare(0, status, -2);
            if (status != -2) return;
        }
        c.put16(session.socket(i), -1);
        notify(session.departed(), i + 1, back);
    }

    void header(Session session, Word i) {
        const Word length = session.length(i), remaining = session.remaining(i);
        c.set(22, headerStart);
        for (;;) {
            const Word at = remaining + 4 + c.u32(length);
            const Int status = Int(call<0x10745710>(0x1073acc0, {session.base, Word(c.i16(session.socket(i))), at, 1}));
            c.compare(0, status, 0);
            if (status <= 0) return disconnect(session, i, status, 0x1073acfc);
            const Word next = keep(4, c.u32(length)) + 1;
            c.s.wr<1>(guest::reg::xer_ca, next == 0);
            record(next);
            c.put32(length, next);
            if (next) continue;
            const Word raw = keep(4, c.u32(remaining));
            c.compare(0, Int(raw), 0);
            if (raw) {
                c.put32(remaining, std::byteswap(raw));
                c.put32(length, c.u32(remaining));
                return;
            }
            // Empty frames consume another header on this same poll.
            c.put32(length, headerStart);
        }
    }

    bool receive(Session session, Word output, Word sender) {
        for (Word i = 0; i < peers; ++i) {
            c.set({{23, i}, {28, 2 * i}, {27, 4 * i}, {26, i * packetCapacity}, {24, 0x18 + 2 * i}});
            const Int socket = c.i16(session.socket(i));
            c.compare(0, socket, -1);
            if (socket == -1) continue;
            c.set(25, session.base + i * 4);
            const Word length = session.length(i), remaining = session.remaining(i);
            const Int progress = c.i32(length);
            c.compare(0, progress, 0);
            if (progress < 0) header(session, i);
            const Int total = c.i32(length);
            c.compare(0, total, 0);
            if (total <= 0) continue;
            for (;;) {
                const Word needed = c.u32(remaining);
                const Word at = session.data(i) + c.u32(length) - needed;
                const Int status =
                    Int(call<0x10745710>(0x1073ad90, {session.base, Word(c.i16(session.socket(i))), at, needed}));
                c.compare(0, status, 0);
                if (status <= 0) {
                    disconnect(session, i, status, 0x1073adcc);
                    break;
                }
                c.put32(remaining, c.u32(remaining) - Word(status));
                const Int left = c.i32(remaining);
                c.compare(0, left, 0);
                if (left > 0) continue;
                c.put16(sender, i + 1);
                c.set(22, session.base + i * 4);
                call<0x10739ef0>(0x1073ad5c, {output, session.data(i), c.u32(length)});
                c.put32(length, headerStart);
                return true;
            }
        }
        c.compare(0, peers, peers);
        return false;
    }
};
inline void pollSession(State& s, Port* port) {
    Receiver f(s, 0x1073a7f0, port);
    auto& c = f.c;
    f.save<21>();
    const Session session{f.keep(29, c.r(3))};
    const Word pool = f.keep(28, c.toc(-0x3e6c));
    c.set(6, session.base + 0xc0000);
    const Word output = f.keep(30, c.r(4)), sender = f.keep(31, c.r(5));
    f.push(0x880);
    f.discover(session, pool);
    f.finish<21>(0x880, f.receive(session, output, sender));
}
} // namespace cm::aot::network

#pragma once
#include "session.hpp"
#include "compat/runtime/source_alert.hpp"
#include <bit>

namespace cm::aot::network {
struct Packets : NetworkCall {
    using NetworkCall::NetworkCall;
    void notify(Word slot, Word peer, Word back) {
        const Word descriptor = keep(12, c.u32(slot));
        c.compare_logical(0, descriptor, 0);
        if (descriptor) {
            call<0x10781320>(back, {peer});
            c.set(2, c.u32(local(0x14)));
        }
    }

    // The game sends the little-endian length as four separate writes.
    // Each can change the handle used by the next one. Only the payload's
    // status is inspected, and only -2 disconnects this peer.
    Word transmit(Session session, Word index, Word data, Word length, Word firstReturn, Word onLoss) {
        const Word header = local(0x38);
        c.put32(header, length);
        c.put32(header, std::byteswap(length));
        auto write = [&](Word back, Word source, Word bytes) {
            return call<0x10745610>(back, {session.base, Word(c.i16(session.socket(index))), source, bytes});
        };
        for (Word byte = 0; byte < 4; ++byte) write(firstReturn + 20 * byte, header + byte, 1);
        const Word status = write(firstReturn + 80, data, length);
        c.s.wr<1>(guest::reg::xer_ca, status <= Word(-2));
        c.set(4, Word(-2) - status);
        const Word ok = keep(29, status != Word(-2));
        record(ok);
        if (!ok) {
            c.put16(session.socket(index), -1);
            if (onLoss) notify(session.departed(), index + 1, onLoss);
        }
        return ok;
    }
    Word send(Session session, Word data, Word length, Word recipient, Word pool, Word message) {
        if (Int(length) <= 0) {
            compat::source_alert(*this, pool, message, {211, 0x44, 0x3c, 0x1073a504}, {40, 52, 65});
            c.set(4, c.toc(-0x7bac));
            c.put8(c.r(4), 0);
            return 0;
        }
        c.set(4, 65536);
        c.compare(0, Int(length), packetCapacity);
        if (length >= packetCapacity) return 0;
        c.set(4, session.base + 0xc0000);
        const bool server = success(c.u8(session.hosting()));
        const Word peer = Word(std::int16_t(recipient));
        if (server) record(peer);
        if (server && !peer) {
            // Broadcast reports the last attempted payload. With no peers
            // the original returns the caller's saved register unchanged.
            Word result = c.r(29);
            for (Word i = 0; i < peers; ++i) {
                c.set({{30, i}, {31, 2 * i}, {25, 0x18 + 2 * i}});
                const Int handle = c.i16(session.socket(i));
                c.compare(0, handle, -1);
                if (handle != -1) result = transmit(session, i, data, length, 0x1073a5b8, 0x1073a644);
                c.compare(0, i + 1, peers);
            }
            return result;
        }
        const Word index = server ? peer - 1 : 0;
        if (server) c.set(25, session.base + 2 * peer);
        const Int handle = c.i16(session.socket(index));
        c.compare(0, handle, -1);
        if (handle == -1) return 0;
        return transmit(session, index, data, length, server ? 0x1073a69c : 0x1073a75c, server ? 0x1073a724 : 0);
    }
};
inline void sendPacket(State& s, Port* port) {
    Packets f(s, 0x1073a4c0, port);
    auto& c = f.c;
    f.save<25>();
    const Word length = f.keep(28, c.r(5));
    f.record(length);
    const Word message = f.keep(25, c.toc(-0x7ba8)), pool = f.keep(31, c.toc(-0x3e6c));
    const Session session{f.keep(26, c.r(3))};
    const Word data = f.keep(27, c.r(4)), peer = f.keep(30, c.r(6));
    f.push(0x90);
    f.finish<25>(0x90, f.send(session, data, length, peer, pool, message));
}
} // namespace cm::aot::network

#pragma once
#include "packets.hpp"

namespace cm::aot::network {
struct Discovery : Packets {
    using Packets::Packets;
    Word packet() const { return local(0x78); }
    Word source() const { return local(0x40); }
    Word count(Session session) const { return Word(c.i16(session.count())); }

    void acceptPeer(Session session) {
        c.s.wr<4>(guest::reg::ctr, peers);
        for (Word i = 0; i < peers; ++i) {
            c.set(22, i);
            const Int socket = c.i16(session.socket(i));
            c.compare(0, socket, -1);
            if (socket != -1) {
                c.s.wr<4>(guest::reg::ctr, peers - i - 1);
                continue;
            }
            const Word accepted = call<0x10745500>(0x1073a848, {session.base});
            c.set(4, session.base + 2 * i);
            c.compare(0, std::int16_t(accepted), -1);
            c.put16(session.socket(i), accepted);
            if (std::int16_t(accepted) != -1) {
                c.set(4, session.base + 4 * i);
                c.put32(session.remaining(i), headerStart);
                c.put32(session.length(i), headerStart);
                notify(session.joined(), i + 1, 0x1073a890);
            }
            return;
        }
        c.set(22, peers);
    }
    void sortServers(Session session) {
        bool changed;
        do {
            changed = false;
            c.set(21, 0);
            for (Word i = 1;; ++i) {
                c.set({{28, i}, {23, fieldBytes * i}});
                const auto n = count(session);
                c.compare(0, Int(i), Int(n));
                if (Int(i) >= Int(n)) break;
                const Word previous = keep(24, session.base + (i - 1) * fieldBytes);
                const Word current = keep(25, session.base + i * fieldBytes);
                const Word a = keep(26, session.name(i - 1)), b = keep(27, session.name(i));
                const Int order = Int(call<0x1077dc90>(0x1073aac8, {a, b}));
                c.compare(0, order, 0);
                if (order <= 0) continue;
                const Word first = keep(24, previous + 0xc37ba);
                call<0x1077dbf0>(0x1073aae4, {packet(), first});
                const Word second = keep(25, current + 0xc37ba);
                call<0x1077dbf0>(0x1073aaf8, {first, second});
                call<0x1077dbf0>(0x1073ab04, {second, packet()});
                call<0x1077dbf0>(0x1073ab10, {packet(), a});
                call<0x1077dbf0>(0x1073ab1c, {a, b});
                call<0x1077dbf0>(0x1073ab28, {b, packet()});
                changed = true;
                c.set(21, 1);
            }
            record(changed);
        } while (changed);
    }
    void addServer(Session session, Word tag, Word end) {
        call<0x10745d80>(0x1073a9d4, {session.base, source(), session.address(end)});
        const Word prefix = call<0x1077dbd0>(0x1073a9dc, {tag});
        call<0x10739ef0>(0x1073aa04, {session.name(count(session)), packet() + prefix + fieldBytes, fieldBytes});
        c.set(22, session.base + 0xc0000);
        Word i = 0;
        for (;; ++i) {
            c.set({{24, i}, {23, i * fieldBytes}});
            const auto n = count(session);
            c.compare(0, Int(i), Int(n));
            if (Int(i) >= Int(n)) break;
            const Word order = call<0x1077dc90>(0x1073aa34, {session.address(n), session.address(i)});
            c.compare(0, Int(order), 0);
            if (!order) break;
        }
        const Word n = count(session);
        c.compare(0, Int(i), Int(n));
        if (i != n || !success(call<0x10745af0>(0x1073aa6c, {session.base, source()}))) return;
        c.set(21, 1);
        c.put16(session.count(), count(session) + 1);
        record(1);
        sortServers(session);
    }

    void removeServer(Session session) {
        const Word address = local(0x44);
        call<0x10745d80>(0x1073ab7c, {session.base, source(), address});
        c.set(22, session.base + 0xc0000);
        Word i = 0;
        for (;; ++i) {
            c.set({{28, i}, {23, i * fieldBytes}});
            const Word n = count(session);
            c.compare(0, Int(i), Int(n));
            if (Int(i) >= Int(n)) {
                // An unknown BYE runs exactly to the end. The original
                // increments the count even though it wrote no new row.
                if (i == n) c.put16(session.count(), n + 1);
                return;
            }
            const Word order = call<0x1077dc90>(0x1073aba0, {address, session.address(i)});
            c.compare(0, Int(order), 0);
            if (order) continue;
            c.set(24, session.base + 0xc0000);
            for (++i;; ++i) {
                c.set({{28, i}, {25, i * fieldBytes}, {23, i * fieldBytes}});
                const Word size = count(session);
                c.compare(0, Int(i), Int(size));
                if (Int(i) >= Int(size)) {
                    c.put16(session.count(), size - 1);
                    break;
                }
                c.set({{26, session.base + i * fieldBytes}, {27, session.base + (i - 1) * fieldBytes}});
                call<0x1077dbf0>(0x1073abe0, {session.address(i - 1), session.address(i)});
                call<0x1077dbf0>(0x1073abf4, {session.name(i - 1), session.name(i)});
            }
        }
    }
    void discover(Session session, Word pool) {
        const bool server = success(c.u8(session.hosting()));
        if (server) acceptPeer(session);
        const Int bytes = Int(call<0x10745a30>(server ? 0x1073a8c4 : 0x1073a980,
                                               {session.base, packet(), 2000, source(), local(0x3c), local(0x38)}));
        c.compare(0, bytes, 0);
        if (bytes <= 0) return;
        if (server) {
            const Word order = call<0x1077dc90>(0x1073a8d8, {packet(), pool + 71});
            c.compare(0, Int(order), 0);
            if (!order) announce(session, pool + 20, packet(), 0x1073a8e8, Announcement::reply);
            return;
        }
        const Word ack = pool + 20;
        const Word size = call<0x1077dbd0>(0x1073a990, {ack});
        const Word order = call<0x1077dcd0>(0x1073a9a0, {packet(), ack, size});
        c.compare(0, Int(order), 0);
        if (!order) {
            const Word n = count(session);
            c.compare(0, Int(n), 9);
            if (Int(n) < 9) return addServer(session, ack, n);
        }
        const Word prefix = call<0x1077dbd0>(0x1073ab54, {pool});
        const Word bye = call<0x1077dcd0>(0x1073ab64, {packet(), pool, prefix});
        c.compare(0, Int(bye), 0);
        if (!bye) removeServer(session);
    }
};
} // namespace cm::aot::network

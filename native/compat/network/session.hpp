#pragma once
#include "compat/runtime/native_call.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "network_adapter.hpp"
#include "tcpip_adapter.hpp"
#include "string_core_adapter.hpp"

namespace cm::aot::network {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
constexpr Word peers = 16, packetCapacity = 50000, fieldBytes = 50, gamePort = 0x1a0b;
constexpr Word headerStart = Word(-4);

// Socket handles are signed shorts. The two parallel word arrays track
// bytes still to read and the original length (negative during framing).
struct Session {
    Word base;
    Word socket(Word index) const { return base + 0x18 + index * 2; }
    Word remaining(Word index) const { return base + 0x38 + index * 4; }
    Word length(Word index) const { return base + 0x78 + index * 4; }
    Word data(Word index) const { return base + 0xb8 + packetCapacity * index; }
    Word active() const { return base + 0xc35b8; }
    Word hosting() const { return base + 0xc35b9; }
    Word joined() const { return base + 0xc35bc; }
    Word departed() const { return base + 0xc35c0; }
    Word count() const { return base + 0xc35c4; }
    Word name(Word index) const { return base + 0xc35c6 + fieldBytes * index; }
    Word address(Word index) const { return base + 0xc37ba + fieldBytes * index; }
};

enum class Announcement { host, reply, departure };

struct NetworkCall : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Word local(Word offset) const { return c.sp() + offset; }
    Word keep(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    bool success(Word value) {
        record(Word(std::int8_t(value)));
        return std::int8_t(value) != 0;
    }
    template <Word Target> Word call(Word back, std::initializer_list<Word> arguments = {}) {
        unsigned i = 3;
        for (Word arg : arguments) c.set(i++, arg);
        auto& s = c.s;
        if constexpr (tcpip::Index::find(Target) != tcpip::Index::missing)
            owned<try_modern_tcpip>(Target, back);
        else if constexpr (Target == 0x10739ef0)
            service<Target, try_modern_memory_primitives, memory_primitives_entries>(
                back, s.memory_primitives_original, s.memory_primitives_entry_original,
                s.memory_primitives_original_resume, s.memory_primitives_observer);
        else if constexpr (Target == 0x1077dbd0 || Target == 0x1077dbf0 || Target == 0x1077dc90 || Target == 0x1077dcd0)
            service<Target, try_modern_string_core, string_core_entries>(
                back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        else if constexpr (Target == 0x107735a0 || Target == 0x10773610)
            service<Target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        else
            external(Target, back);
        return c.r(3);
    }

    // Discovery and shutdown use the same fixed-size address field. The
    // shutdown packet reserves both fields but only fills the first.
    void announce(Session session, Word tag, Word buffer, Word firstReturn, Announcement kind) {
        const bool goodbye = kind == Announcement::departure;
        auto size = [&](Word offset) { return call<0x1077dbd0>(firstReturn + offset, {tag}); };
        const Word prefix = size(0);
        call<0x10739ef0>(firstReturn + 16, {buffer, tag, prefix});
        const Word at = buffer + size(24);
        call<0x10739ef0>(firstReturn + 48, {at, session.address(0), fieldBytes});
        if (!goodbye) {
            const Word name = buffer + fieldBytes + size(56);
            call<0x10739ef0>(firstReturn + 80, {name, session.name(0), fieldBytes});
        }
        const Word bytes = size(goodbye ? 56 : 88) + 2 * fieldBytes;
        const Word back = firstReturn + (goodbye ? 92 : 124);
        if (kind == Announcement::reply) {
            const Word route = c.u32(local(0x3c));
            const Word port = Word(c.i16(local(0x38)));
            call<0x10745960>(back, {session.base, buffer, bytes, gamePort, local(0x40), route, port});
        } else
            call<0x10745960>(back, {session.base, buffer, bytes, gamePort, 0, 0, 0});
    }
};

inline void initialize(State& s, Port* port) {
    NetworkCall f(s, 0x10739f70, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const auto departed = f.keep(31, c.r(6));
    f.spill(30);
    const auto joined = f.keep(30, c.r(5));
    f.spill(29);
    const auto ready = f.keep(29, c.r(4));
    c.set(4, peers);
    f.push(80);
    // The transport constructor receives the session through a writable
    // argument slot. Reload it after the call and at subsequent boundaries.
    const Word slot = f.local(0x68);
    c.put32(slot, c.r(3));
    f.call<0x10744fc0>(0x10739fa4, {c.u32(slot)});
    const auto current = [&] { return Session{c.u32(slot)}; };
    c.put16(current().count(), 0);
    c.put8(current().hosting(), 0);
    c.put8(current().active(), 0);
    for (Word i = 0; i < peers; ++i) c.put16(current().socket(i), -1);
    const auto last = current();
    c.compare(0, peers, peers);
    c.put32(last.joined(), joined);
    c.put32(current().departed(), departed);
    c.put8(ready, 1);
    // Residue of the final group of eight socket stores.
    c.set(
        {{4, peers}, {5, last.base}, {6, last.base}, {7, last.base}, {8, last.base}, {9, last.base}, {10, last.base}});
    if (f.success(f.call<0x107450b0>(0x1073a074, {current().base})))
        f.call<0x10745810>(0x1073a088, {current().base, gamePort});
    else
        c.put8(ready, 0);
    f.restore<29>(80, current().base);
}

inline void releaseTransport(NetworkCall& f, Word owner, Word deletion, Word back) {
    auto& c = f.c;
    f.call<0x10745110>(back, {owner});
    const Word storage = c.u32(owner);
    c.compare_logical(0, storage, 0);
    if (storage) f.call<0x10773610>(back + 16, {storage});
    f.record(Word(std::int16_t(deletion)));
    if (std::int16_t(deletion) > 0) f.call<0x107735a0>(back + 32, {owner});
}
inline void destroyTransport(State& s, Port* port) {
    NetworkCall f(s, 0x1073a0c0, port);
    f.save<32>();
    f.spill(31);
    const Word deletion = f.keep(31, f.c.r(4));
    f.spill(30);
    const Word owner = f.keep(30, f.c.r(3));
    f.record(owner);
    f.push(64);
    if (owner) releaseTransport(f, owner, deletion, 0x1073a0e4);
    f.restore<30>(64, owner);
}
inline void destroySession(State& s, Port* port) {
    NetworkCall f(s, 0x1073a120, port);
    f.save<32>();
    f.spill(31);
    const Word pool = f.keep(31, f.c.toc(-0x3e6c));
    f.spill(30);
    const Word deletion = f.keep(30, f.c.r(4));
    f.spill(29);
    const Session session{f.keep(29, f.c.r(3))};
    f.record(session.base);
    f.push(0x820);
    if (session.base) {
        if (f.success(f.c.u8(session.hosting())))
            f.announce(session, pool, f.local(0x38), 0x1073a160, Announcement::departure);
        // The derived destructor shuts down before the base does it again.
        f.call<0x10745110>(0x1073a1c4, {session.base});
        f.c.compare_logical(0, session.base, 0);
        releaseTransport(f, session.base, deletion, 0x1073a1d4);
    }
    f.restore<29>(0x820, session.base);
}

inline void listAddresses(State& s, Port* port) {
    NetworkCall f(s, 0x1073a220, port);
    auto& c = f.c;
    f.save<27>();
    const Word output = f.keep(28, c.r(4)), owner = f.keep(27, c.r(3));
    f.push(256);
    f.call<0x10745b00>(0x1073a244, {owner, f.local(0x3c), f.local(0x38)});
    for (Word i = 0;; ++i) {
        const Int count = c.i16(f.local(0x38));
        c.compare(0, Int(i), count);
        if (Int(i) >= count) return f.finish<27>(256, Word(count));
        c.set({{29, i}, {30, 8 * i}, {31, 20 * i}});
        f.call<0x10745d80>(0x1073a268, {owner, f.local(0x3c) + 8 * i, output + 20 * i});
    }
}
inline void closePeer(State& s, Port* port) {
    NetworkCall f(s, 0x1073a480, port);
    auto& c = f.c;
    f.save<32>();
    f.save_link();
    const Int peer = std::int16_t(c.r(4));
    f.record(Word(peer));
    f.allocate_frame(64);
    if (peer > 0) {
        c.compare(0, peer, peers);
        if (peer <= Int(peers)) {
            const Session session{c.r(3)};
            f.call<0x107451a0>(0x1073a4b0, {session.base, Word(c.i16(session.socket(peer - 1)))});
        }
    }
    f.finish<32>(64, c.r(3));
}

// Names can repeat. Resolve every match and retain the last address.
// When none matches, the supplied string itself goes to the resolver.
inline void connect(NetworkCall& f, Session session, Word requested) {
    auto& c = f.c;
    const Word manual = c.toc(-0x7bb0) + 0x2c60;
    c.set({{24, manual}, {27, 0}, {28, session.base + 0xc0000}});
    c.put8(manual, 1);
    Word address = requested;
    for (Word i = 0;; ++i) {
        c.set({{23, i}, {26, fieldBytes * i}});
        const Int count = c.i16(session.count());
        c.compare(0, Int(i), count);
        if (Int(i) >= count) break;
        c.set(25, session.base + i * fieldBytes);
        const Word order = f.call<0x1077dc90>(0x1073a3e0, {requested, session.name(i)});
        c.compare(0, Int(order), 0);
        if (!order) {
            c.put8(manual, 0);
            address = f.keep(31, session.address(i));
        }
    }
    c.put8(session.hosting(), 0);
    c.put32(session.length(0), headerStart);
    const Word endpoint = f.local(0x38);
    f.call<0x10745d50>(0x1073a42c, {session.base, endpoint, address});
    const Word socket = f.call<0x10745360>(0x1073a43c, {session.base, gamePort, endpoint});
    c.put16(session.socket(0), socket);
    c.compare(0, std::int16_t(socket), -1);
    if (std::int16_t(socket) != -1) {
        f.call<0x10745930>(0x1073a454, {session.base});
        c.put8(session.active(), 1);
    }
}
inline void startSession(State& s, Port* port) {
    NetworkCall f(s, 0x1073a2a0, port);
    auto& c = f.c;
    f.save<23>();
    const Word name = f.keep(30, c.r(5)), pool = f.keep(27, c.toc(-0x3e6c));
    const Session session{f.keep(29, c.r(3))};
    const Word client = f.keep(23, c.r(4));
    c.set(31, name);
    f.push(0x840);
    if (!f.success(f.call<0x107450b0>(0x1073a2c8))) return f.finish<23>(0x840, 0);
    f.record(client & 255);
    if (client & 255)
        connect(f, session, name);
    else {
        c.put8(session.hosting(), 1);
        if (f.success(f.call<0x10745220>(0x1073a2f8, {session.base, gamePort}))) c.put8(session.active(), 1);
        f.call<0x1077dbf0>(0x1073a31c, {session.name(0), name});
        f.announce(session, pool + 20, f.local(0x3c), 0x1073a324, Announcement::host);
    }
    f.finish<23>(0x840, c.u8(session.active()));
}
} // namespace cm::aot::network

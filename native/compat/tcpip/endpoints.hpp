#pragma once
#include "lifetime.hpp"
#include "options.hpp"

namespace cm::aot::tcpip {
struct Endpoints : Call {
    using Call::Call;
    Word temporary() const { return local(0x38); }
    Word address() const { return local(0x3c); }
    Word request() const { return local(0x4c); }
    // Incoming and outgoing connection records use different length
    // fields in the same 40-byte Open Transport call structure.
    void prepareRequest(Word back, bool incoming) {
        platform(0x10781128, back, {request(), 40});
        c.put32(request() + 8, address());
        c.put32(request() + (incoming ? 0 : 4), 16);
    }
    Word install(Transport t, Word index) {
        const Word endpoint = keep(5, c.u32(temporary()));
        const Word table = keep(4, c.u32(t.slots()));
        c.put32(table + 4 * Word(std::int16_t(index)), endpoint);
        return index;
    }
    Word listenOn(Transport t, Word number) {
        if (!present(c.u32(t.slots())) || !activate(t, 0x10745270, true)) return 0;
        if (present(c.u32(t.listener()))) release(t, t.listener(), 0x107452b8);
        const Word listener = invoke(0x10745ba0, 0x107452cc, {t.base, c.toc(-0x3e50) + 29, 0});
        c.compare_logical(0, listener, 0);
        c.put32(temporary(), listener);
        if (!listener) return 0;
        platform(0x107808b8, 0x107452f0, {address(), number, 0});
        c.put32(request() + 8, address());
        const Word handle = c.u32(temporary());
        c.put32(request() + 4, 16);
        c.put32(request() + 12, 1);
        if (failed(platform(0x10781248, 0x1074531c, {handle, request(), 0}))) {
            release(t, temporary(), 0x10745334);
            return 0;
        }
        c.put32(t.listener(), c.u32(temporary()));
        return 1;
    }
    Word connectTo(Transport t, Word number, Word destination, Word pool) {
        if (!present(c.u32(t.slots())) || !activate(t, 0x107453b4, true)) return invalid;
        const Word index = keep(29, invoke(0x10745db0, 0x107453ec, {t.base}));
        c.compare(0, std::int16_t(index), -1);
        if (std::int16_t(index) == -1) return invalid;
        const Word endpoint = invoke(0x10745ba0, 0x10745414, {t.base, pool + 42, 0});
        c.compare_logical(0, endpoint, 0);
        c.put32(temporary(), endpoint);
        if (!endpoint) return invalid;
        if (failed(platform(0x10781248, 0x10745434, {endpoint, 0, 0}))) {
            release(t, temporary(), 0x1074544c);
            return invalid;
        }
        platform(0x107808b8, 0x10745464, {address(), number, c.u32(destination)});
        prepareRequest(0x10745474, false);
        if (failed(platform(0x10781278, 0x10745498, {c.u32(temporary()), request(), 0}))) {
            release(t, temporary(), 0x107454b0);
            args({local(0x74), pool + 46, destination, number & 0xffff});
            auto& s = c.s;
            service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
                0x107454c4, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
            return invalid;
        }
        return install(t, index);
    }
    Word accept(Transport t) {
        if (!present(c.u32(t.slots()))) return invalid;
        prepareRequest(0x10745534, true);
        if (failed(platform(0x10781140, 0x10745554, {c.u32(t.listener()), request()}))) return invalid;
        const Word endpoint = invoke(0x10745ba0, 0x10745574, {t.base, c.toc(-0x3e50) + 42, 0});
        c.set(4, endpoint);
        record(endpoint);
        c.put32(temporary(), endpoint);
        if (!endpoint) return invalid;
        if (failed(platform(0x107811d0, 0x10745594, {c.u32(t.listener()), endpoint, request()}))) {
            release(t, temporary(), 0x107455ac);
            return invalid;
        }
        // A free slot is sought only after accepting the new connection.
        const Word index = invoke(0x10745db0, 0x107455bc, {t.base});
        c.compare(0, std::int16_t(index), -1);
        if (std::int16_t(index) == -1) {
            release(t, temporary(), 0x107455d4);
            return invalid;
        }
        return install(t, index);
    }
    Word discover(Transport t, Word number) {
        if (!activate(t, 0x1074584c, true)) return 0;
        invoke(0x10745930, 0x10745884, {t.base});
        const Word endpoint = invoke(0x10745ba0, 0x10745898, {t.base, c.toc(-0x3e50) + 80, 1});
        c.put32(t.datagram(), endpoint);
        if (!present(c.u32(t.datagram()))) return 0;
        const Word host = local(0x48), bind = local(0x38);
        platform(0x107808b8, 0x107458c0, {host, number, 0});
        c.put32(bind + 8, host);
        c.put32(bind + 4, 16);
        c.put32(bind + 12, 1);
        if (failed(platform(0x10781248, 0x107458ec, {c.u32(t.datagram()), bind, 0}))) {
            release(t, t.datagram(), 0x10745904);
            return 0;
        }
        return 1;
    }
};
inline void listen(State& s, Port* port) {
    Endpoints f(s, 0x10745220, port);
    f.save<32>();
    f.spill(31);
    const Word number = f.keep(31, f.c.r(4));
    f.spill(30);
    const Transport t{f.keep(30, f.c.r(3))};
    f.push(112);
    f.restore<30>(112, f.listenOn(t, number));
}
inline void connectPeer(State& s, Port* port) {
    Endpoints f(s, 0x10745360, port);
    f.save<27>();
    const Word pool = f.keep(30, f.c.toc(-0x3e50));
    const Transport t{f.keep(31, f.c.r(3))};
    const Word number = f.keep(27, f.c.r(4)), destination = f.keep(28, f.c.r(5));
    f.push(400);
    f.finish<27>(400, f.connectTo(t, number, destination, pool));
}
inline void acceptPeer(State& s, Port* port) {
    Endpoints f(s, 0x10745500, port);
    f.save<32>();
    f.spill(31);
    const Transport t{f.keep(31, f.c.r(3))};
    f.push(128);
    f.restore<31>(128, f.accept(t));
}
inline void openDiscovery(State& s, Port* port) {
    Endpoints f(s, 0x10745810, port);
    f.save<32>();
    f.spill(31);
    const Word number = f.keep(31, f.c.r(4));
    f.spill(30);
    const Transport t{f.keep(30, f.c.r(3))};
    f.push(96);
    f.restore<30>(96, f.discover(t, number));
}
} // namespace cm::aot::tcpip

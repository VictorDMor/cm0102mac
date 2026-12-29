#include "compat/network/receive.hpp"
#include "utility_object.hpp"
#include <random>
#include "support/return_comparison.hpp"

namespace cm::aot {
bool network_reference(State&, std::uint32_t, bool);
void network_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape network_shape(Word);
}
namespace cm::checks::net {
using namespace cm::checks::isolated;
using namespace cm::aot::network;
using guest::Cpu;
Suite<network_reference> suite("NETWORK.CPP");
constexpr Session host{fixture + 0x10000};
constexpr Word pool = fixture + 0x200, flag = fixture + 0x400, message = fixture + 0x500, systemBase = fixture + 0x1000;
constexpr Word result = fixture + 0x5000, text = fixture + 0x6000, callback = fixture + 0x9000;
auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0xe0000);
    s->memory.map(stack - 0x2000, 0x2200);
    s->memory.map(toc - 0x8000, 0x8000);
    s->budget = 100000;
    s->pc = entry;
    Cpu c(*s);
    for (Word i = 0; i < 32; ++i) c.set(i, 0x83410000 + i * 47);
    c.set({{1, stack}, {2, toc}, {3, host.base}, {4, result}, {5, callback}, {6, callback + 8}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x3e6c, pool);
    c.put32(toc - 0x7bac, flag);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bb0, systemBase);
    for (Word i = 0; i < peers; ++i) c.put16(host.socket(i), -1);
    return s;
}
Word unexpected(Word target) {
    throw std::runtime_error("Unexpected service " + hex_address(target));
}
void lifetime() {
    for (Word ready : {0, 1, 256}) {
        auto s = input(0x10739f70);
        check_return(suite, *s, initialize, [=](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            switch (target) {
            case 0x10744fc0:
                c.put32(host.base, text);
                return host.base;
            case 0x107450b0:
                return ready;
            case 0x10745810:
                return 0;
            default:
                return unexpected(target);
            }
        });
    }
    for (Word index : {0, 1, 16, 17, 65535, 65537}) {
        auto s = input(0x1073a480);
        Cpu c(*s);
        c.set(4, index);
        c.put16(host.socket(15), -3);
        check_return(suite, *s, closePeer, [](State&, Word target, unsigned) -> Word {
            return target == 0x107451a0 ? 1 : unexpected(target);
        });
    }
    for (int count : {-1, 0, 1, 4}) {
        auto s = input(0x1073a220);
        check_return(suite, *s, listAddresses, [=](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            if (target == 0x10745b00)
                c.put16(c.r(5), count);
            else if (target == 0x10745d80)
                c.put32(c.r(5), c.r(4));
            else
                return unexpected(target);
            return 0;
        });
    }
}
void put(Cpu c, Word at, std::string_view value) {
    for (char ch : value) c.put8(at++, ch);
    c.put8(at, 0);
}
Word strings(Cpu c, Word target) {
    const Word a = c.r(3), b = c.r(4);
    switch (target) {
    case 0x1077dbd0: {
        Word length = 0;
        while (c.u8(a + length)) ++length;
        return length;
    }
    case 0x10739ef0: {
        const auto bytes = c.s.memory.copy_out(b, c.r(5));
        c.s.memory.copy_in(a, bytes);
        return a;
    }
    case 0x1077dbf0:
        for (Word i = 0;; ++i) {
            const auto ch = c.u8(b + i);
            c.put8(a + i, ch);
            if (!ch) return a;
        }
    case 0x1077dc90:
    case 0x1077dcd0:
        for (Word i = 0; target == 0x1077dc90 || i < c.r(5); ++i) {
            const auto x = c.u8(a + i), y = c.u8(b + i);
            if (!x || x != y) return Word(x - y);
        }
        return 0;
    default:
        return unexpected(target);
    }
}
Word alerts(Word target) {
    switch (target) {
    case 0x10739890:
    case 0x10768810:
    case 0x1077b720:
    case 0x10769b60:
    case 0x1076f7d0:
        return 0;
    default:
        return unexpected(target);
    }
}
void bufferInit(State& s, Port* port) {
    utility_object::invoke(s, 5, port);
}
void bufferFree(State& s, Port* port) {
    utility_object::invoke(s, 6, port);
}
void cleanup() {
    for (Word entry : {0x1073a0c0, 0x1073a120, 0x1073aee0}) {
        for (unsigned mode = 0; mode < 5; ++mode) {
            auto s = input(entry);
            Cpu c(*s);
            c.set(3, mode ? host.base : 0);
            c.set(4, mode == 2 ? 1 : mode == 3 ? 0xffff : 0);
            c.put32(host.base, mode == 1 ? 0 : text);
            c.put8(host.hosting(), mode == 4);
            put(c, pool, "bye");
            put(c, host.address(0), "first");
            auto body = entry == 0x1073a0c0 ? destroyTransport : entry == 0x1073a120 ? destroySession : bufferFree;
            check_return(suite, *s, body, [](State& v, Word target, unsigned) -> Word {
                Cpu c(v);
                switch (target) {
                case 0x10745110:
                case 0x10773610:
                case 0x107735a0:
                    return 0;
                case 0x10745960:
                    require(c.r(5) == 103 && c.u8(c.r(4) + 3) == 'f', "Departure size and address");
                    return 1;
                default:
                    return strings(c, target);
                }
            });
        }
    }
    for (Word storage : {0u, text}) {
        auto s = input(0x1073ae10);
        Cpu(*s).set(4, 233);
        check_return(suite, *s, bufferInit,
                     [=](State&, Word target, unsigned) { return target == 0x107735f0 ? storage : alerts(target); });
    }
}
void start() {
    for (unsigned mode = 0; mode < 7; ++mode) {
        auto s = input(0x1073a2a0);
        Cpu c(*s);
        c.set({{4, mode < 3 ? 256u : 1u}, {5, text}});
        put(c, text, "host");
        put(c, pool + 20, "ack");
        c.put16(host.count(), mode > 3 ? 3 : 0);
        for (unsigned i = 0; i < 3; ++i) {
            put(c, host.name(i), mode > 4 && i != 1 ? "host" : "other");
            put(c, host.address(i), "route");
        }
        check_return(suite, *s, startSession, [=](State& v, Word target, unsigned) -> Word {
            Cpu cpu(v);
            switch (target) {
            case 0x107450b0:
                return mode != 0;
            case 0x10745220:
                return mode == 2;
            case 0x10745960:
                require(cpu.r(5) == 103 && cpu.u8(cpu.r(4) + 53) == 'h', "Announcement fields");
                return 1;
            case 0x10745d50:
                require(cpu.r(5) == (mode > 4 ? host.address(2) : text), "Last matching address");
                cpu.put32(cpu.r(4), 7);
                return 0;
            case 0x10745360:
                return mode == 6 ? 0xffff : 2;
            case 0x10745930:
                return 0;
            default:
                return strings(cpu, target);
            }
        });
    }
}
void notify(Cpu c) {
    require(c.r(12) == callback && c.r(3) >= 1 && c.r(3) <= peers, "Peer callback");
    c.put32(c.sp() + 20, c.r(2));
    c.put16(result + 8, c.r(3));
}
void sends() {
    for (Word length : {0u, Word(-1), 50000u, 50001u}) {
        auto s = input(0x1073a4c0);
        Cpu(*s).set(5, length);
        check_return(suite, *s, sendPacket, [](State&, Word target, unsigned) { return alerts(target); });
    }
    for (Word recipient : {0u, 16u, 65537u})
        for (unsigned mode = 0; mode < 6; ++mode) {
            auto s = input(0x1073a4c0);
            Cpu c(*s);
            const Word length = mode == 5 ? 49999 : 257;
            c.set({{4, host.data(0)}, {5, length}, {6, recipient}});
            const bool server = recipient != 65537;
            c.put8(host.hosting(), server);
            if (mode) {
                c.put16(host.socket(0), 1);
                if (server) c.put16(host.socket(15), 9);
            }
            if (mode == 3 || mode == 5) c.put32(host.departed(), callback);
            check_return(suite, *s, sendPacket, [=](State& v, Word target, unsigned) -> Word {
                Cpu cpu(v);
                if (target == 0x10781320) {
                    notify(cpu);
                    return 0;
                }
                if (target != 0x10745610) return unexpected(target);
                if (cpu.r(6) == 1) {
                    const Word index = cpu.r(5) - (cpu.sp() + 0x38);
                    require(index < 4 && cpu.u8(cpu.r(5)) == std::uint8_t(length >> (8 * index)), "Header order");
                    return mode == 4 ? Word(-2) : 1;
                }
                require(cpu.r(6) == length && cpu.r(5) == host.data(0), "Payload");
                if (mode == 2 || mode == 3 || (mode == 5 && cpu.r(4) == 1)) return Word(-2);
                return mode == 4 ? Word(-1) : length;
            });
        }
}
// Re-run just the reference for a direct assertion on a preserved quirk.
// The ordinary checks above still compare both routes and their effects.
void emptyBroadcast() {
    for (Word previous : {0u, 0x45321101u}) {
        auto s = input(0x1073a4c0);
        Cpu c(*s);
        c.set({{4, text}, {5, 32}, {6, 0}, {29, previous}});
        c.put8(host.hosting(), 1);
        check_return(suite, *s, sendPacket, {});
        Plan plan{};
        Services services(plan);
        Effects writes;
        require(suite.run(*s, services, writes, nullptr).empty() && services.calls.empty() && c.r(3) == previous,
                "Empty broadcast residue");
    }
}

void servers() {
    for (unsigned mode = 0; mode < 14; ++mode) {
        auto s = input(0x1073a7f0);
        Cpu c(*s);
        put(c, pool, "bye");
        put(c, pool + 20, "ack");
        put(c, pool + 71, "req");
        put(c, host.name(0), "B");
        put(c, host.name(1), "C");
        put(c, host.address(0), "one");
        put(c, host.address(1), "two");
        c.put16(host.count(), mode == 9 ? 9 : mode == 10 ? 0 : 2);
        c.put8(host.hosting(), mode < 5);
        c.set(5, result + 16);
        if (mode == 0)
            for (Word i = 0; i < peers; ++i) c.put16(host.socket(i), i);
        if (mode == 2 || mode == 4) c.put32(host.joined(), callback);
        if (mode == 3) c.put16(host.socket(0), 7);
        // Make the post-discovery count visible to the next dependency.
        if (mode >= 5) c.put16(host.socket(0), 3);
        for (Word i = 0; i < peers; ++i) c.put32(host.length(i), headerStart);
        check_return(suite, *s, pollSession, [=](State& v, Word target, unsigned) -> Word {
            Cpu cpu(v);
            switch (target) {
            case 0x10745500:
                return mode == 1 ? Word(-1) : 3;
            case 0x10781320:
                notify(cpu);
                return 0;
            case 0x10745a30:
                if (mode == 0 || mode == 5) return 0;
                put(cpu, cpu.r(4), mode == 1 || mode == 6 ? "?" : mode < 5 ? "req" : mode >= 11 ? "bye" : "ack");
                put(cpu, cpu.r(4) + 53, "A");
                cpu.put32(cpu.r(7), 0x2a);
                cpu.put16(cpu.r(8), 0xfffe);
                return 103;
            case 0x10745960:
                require(cpu.r(8) == 0x2a && cpu.r(9) == Word(-2), "Return route");
                return 1;
            case 0x10745d80:
                put(cpu, cpu.r(5), mode == 7 || mode == 11 ? "one" : mode == 12 ? "two" : "three");
                return 0;
            case 0x10745af0:
                return 1;
            case 0x10745710:
                if (mode == 8)
                    require(cpu.u8(host.name(0)) == 'A' && cpu.u8(host.address(0)) == 't' && cpu.i16(host.count()) == 3,
                            "Sorted servers");
                if (mode == 11 || mode == 12) require(cpu.i16(host.count()) == 1, "Known departure");
                if (mode == 13)
                    require(cpu.i16(host.count()) == 3 && cpu.u8(host.name(2)) == 0, "Unknown departure grows list");
                return 0;
            default:
                return strings(cpu, target);
            }
        });
    }
}

// Each run starts from its own copy of the read script. Positive replies
// actually populate the requested range. A zero leaves an incomplete frame.
struct Stream {
    std::vector<int> chunks;
    Word length;
    bool leadingEmpty = false;
    Word operator()(State& v, Word target, unsigned sequence) const {
        Cpu c(v);
        switch (target) {
        case 0x10745a30:
            return 0;
        case 0x10781320:
            notify(c);
            return 0;
        case 0x10739ef0:
            return strings(c, target);
        case 0x10745710:
            break;
        default:
            return unexpected(target);
        }
        const Word at = c.r(5);
        const Word index = sequence - 2;
        require(index < chunks.size(), "Read script exhausted");
        const int take = chunks[index];
        if (take <= 0) return Word(take);
        require(Word(take) <= c.r(6), "Read size");
        if (at < host.data(0)) {
            const Word byte = (at - host.remaining(0)) % 4;
            c.put8(at, leadingEmpty && index < 4 ? 0 : length >> (8 * byte));
        } else
            for (int i = 0; i < take; ++i) c.put8(at + i, 0x42 + index);
        return take;
    }
};
void reads() {
    for (int failure : {0, -1, -2})
        for (bool callbackSet : {false, true})
            for (bool payload : {false, true}) {
                auto s = input(0x1073a7f0);
                Cpu c(*s);
                c.set(5, result + 16);
                c.put16(host.socket(2), 2);
                c.put32(host.length(2), payload ? 5 : headerStart);
                c.put32(host.remaining(2), 3);
                if (callbackSet) c.put32(host.departed(), callback);
                check_return(suite, *s, pollSession, Stream{{failure}, 5});
            }
    for (int kind = 0; kind < 6; ++kind) {
        auto s = input(0x1073a7f0);
        Cpu c(*s);
        c.set(5, result + 16);
        c.put16(host.socket(15), 1);
        c.put32(host.length(15), kind == 4 ? 0 : headerStart);
        const Stream streams[] = {{{1, 1, 1, 1, 2, 3}, 5}, {{1, 0}, 5}, {{1, 1, 1, 1, 1, 1, 1, 1, 5}, 5, true},
                                  {{1, 1, 1, 1, 2, 0}, 5}, {{}, 0},     {{1, 1, 1, 1, 0}, 257}};
        check_return(suite, *s, pollSession, streams[kind]);
    }
}
void variations() {
    constexpr Word seed = 0x4e455431;
    std::mt19937 random(seed);
    for (unsigned trial = 0; trial < 8; ++trial) try {
            const Word peer = random() % peers, length = 2 + random() % (packetCapacity - 2);
            const Word handle = random() % peers, deletion = random(), count = random() % 16;
            const Word position = 1 + random() % (length - 1);
            for (Word entry : {0x10739f70, 0x1073a0c0, 0x1073a120, 0x1073a220, 0x1073a2a0, 0x1073a480, 0x1073a4c0,
                               0x1073a7f0, 0x1073ae10, 0x1073aee0}) {
                auto s = input(entry);
                Cpu c(*s);
                c.put16(host.socket(peer), handle);
                c.put32(host.base, text);
                c.set(29, random());
                c.set(7, random());
                c.set(8, random());
                switch (entry) {
                case 0x10739f70:
                    c.set(5, random() % 2 ? callback : 0);
                    check_return(suite, *s, initialize, [=](State&, Word target, unsigned) -> Word {
                        if (target == 0x10744fc0) return host.base;
                        if (target == 0x107450b0) return trial % 2;
                        return target == 0x10745810 ? 1 : unexpected(target);
                    });
                    break;
                case 0x1073a0c0:
                case 0x1073a120:
                case 0x1073aee0:
                    c.set(4, deletion);
                    check_return(suite, *s,
                                 entry == 0x1073a0c0   ? destroyTransport
                                 : entry == 0x1073a120 ? destroySession
                                                       : bufferFree,
                                 [](State&, Word target, unsigned) -> Word {
                                     if (target == 0x10745110 || target == 0x107735a0 || target == 0x10773610) return 0;
                                     return unexpected(target);
                                 });
                    break;
                case 0x1073a220:
                    check_return(suite, *s, listAddresses, [=](State& v, Word target, unsigned n) -> Word {
                        Cpu cpu(v);
                        if (target == 0x10745b00)
                            cpu.put16(cpu.r(5), count);
                        else if (target == 0x10745d80)
                            cpu.put32(cpu.r(5), n);
                        else
                            return unexpected(target);
                        return 0;
                    });
                    break;
                case 0x1073a2a0:
                    c.set({{4, 1}, {5, text}});
                    c.put16(host.count(), count % 9);
                    put(c, text, "peer");
                    for (Word i = 0; i < count % 9; ++i) put(c, host.name(i), random() % 2 ? "peer" : "other");
                    check_return(suite, *s, startSession, [=](State& v, Word target, unsigned) -> Word {
                        if (target == 0x107450b0) return 1;
                        if (target == 0x10745d50 || target == 0x10745930) return 0;
                        if (target == 0x10745360) return handle;
                        return strings(Cpu(v), target);
                    });
                    break;
                case 0x1073a480:
                    c.set(4, (random() & 0xffff0000u) + peer + 1);
                    check_return(suite, *s, closePeer, [=](State& v, Word target, unsigned) -> Word {
                        require(target == 0x107451a0 && Cpu(v).r(4) == handle, "Close handle");
                        return 1;
                    });
                    break;
                case 0x1073a4c0:
                    c.put8(host.hosting(), 1);
                    c.set({{4, host.data(0)}, {5, length}, {6, peer + 1}});
                    check_return(suite, *s, sendPacket, [=](State& v, Word target, unsigned n) -> Word {
                        require(target == 0x10745610, "Peer send");
                        Cpu cpu(v);
                        // The transport may change the handle between writes.
                        if (n == 2) cpu.put16(host.socket(peer), (handle + 1) % peers);
                        return cpu.r(6);
                    });
                    break;
                case 0x1073a7f0:
                    c.set({{4, host.data((peer + 1) % peers)}, {5, result}});
                    c.put32(host.length(peer), length);
                    c.put32(host.remaining(peer), length - position);
                    c.put8(host.data(peer), trial + 1);
                    check_return(suite, *s, pollSession, Stream{{int(length - position)}, length});
                    break;
                case 0x1073ae10:
                    c.set(4, length);
                    check_return(suite, *s, bufferInit, [=](State& v, Word target, unsigned) {
                        require(target == 0x107735f0 && Cpu(v).r(3) == length, "Allocation size");
                        return host.data(peer);
                    });
                    break;
                }
            }
        } catch (const std::exception& error) {
            throw std::runtime_error("Seed " + hex_address(seed) + " trial " + std::to_string(trial) + " " +
                                     error.what());
        }
}

void interruptions() {
    auto s = input(0x1073ae10);
    Cpu(*s).set(4, 97);
    // Also stop at ExitToShell instead of making the test service return.
    check_return(
        suite, *s, bufferInit,
        [](State&, Word target, unsigned) -> Word { return target == 0x107735f0 ? 0 : alerts(target); }, 6);
    s = input(0x1073a4c0);
    Cpu c(*s);
    c.set({{4, text}, {5, 100}, {6, 1}});
    c.put8(host.hosting(), 1);
    c.put16(host.socket(0), 4);
    c.put32(host.departed(), callback);
    check_return(
        suite, *s, sendPacket,
        [](State&, Word target, unsigned n) -> Word {
            require(target == 0x10745610, "Interrupted send");
            return n == 5 ? Word(-2) : 1;
        },
        6);
    s = input(0x1073a7f0);
    Cpu(*s).put16(host.socket(0), 1);
    Cpu(*s).put32(host.length(0), headerStart);
    check_return(suite, *s, pollSession, Stream{{1, 1, 1, 1}, 5}, 6);
}

bool canTake(Word pc) {
    // The derived destructor already rejected null and the shutdown
    // call preserves the session register. The address filter at
    // 0x10745af0 consists solely of returning 1.
    return pc != 0x1073a1c8 && pc != 0x1073aa70;
}
void report() {
    unsigned returns = 0, stops = 0;
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.returned && stats.result_control && stats.call_control, hex_address(entry) + " controls");
        returns += stats.returned;
        stops += stats.interrupted;
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << '\n';
    }
    const auto counts = check_coverage("NETWORK.CPP", suite.totals, network_shape, reachable, canTake);
    require(counts == CoverageTotals{10, 991, 991, 73, 144, 101} && stops == 3, "Network coverage");
    std::cout << returns << " matching returns including 80 mutations, " << stops << " interrupted calls\n";
}
} // namespace cm::checks::net
int main() try {
    using namespace cm::checks::net;
    lifetime();
    cleanup();
    start();
    sends();
    emptyBroadcast();
    servers();
    reads();
    variations();
    interruptions();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

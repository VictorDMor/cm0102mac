#include "compat/tcpip/endpoints.hpp"
#include "compat/tcpip/streams.hpp"
#include "compat/tcpip/datagrams.hpp"
#include "support/return_comparison.hpp"
#include <random>

namespace cm::aot {
bool tcpip_reference(State&, std::uint32_t, bool);
void tcpip_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape tcpip_shape(Word);
}
namespace cm::checks::transport {
using namespace cm::checks::isolated;
using namespace cm::aot::tcpip;
using guest::Cpu;
Suite<tcpip_reference> suite("TCPIP.CPP");
constexpr Transport object{fixture + 0x1000};
constexpr Word slots = fixture + 0x2000, buffer = fixture + 0x3000, endpoint = 0x5405;
auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x10000);
    s->memory.map(stack - 0x2000, 0x2200);
    s->memory.map(toc - 0x8000, 0x8000);
    s->budget = 100000;
    s->pc = entry;
    Cpu c(*s);
    for (Word i = 0; i < 32; ++i) c.set(i, 0x80002000 + i * 23);
    c.set({{1, stack}, {2, toc}, {3, object.base}, {4, 1}, {5, buffer}, {6, 5}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x3e50, fixture + 0x6000);
    c.put32(toc - 0x7ba8, fixture + 0x7000);
    c.put32(toc - 0x7bac, fixture + 0x7800);
    c.put32(object.base, slots);
    c.put16(object.capacity(), 3);
    c.put32(slots + 4, endpoint);
    c.put32(object.context(), 0x4242);
    return s;
}
// Simulate the descriptor's save and a distinct callee TOC. The guest
// caller must restore the saved value after each native service.
void descriptor(Cpu c) {
    require(c.r(2) == toc, "Lost import TOC");
    c.put32(c.sp() + 20, c.r(2));
    c.set(2, 0x20002000);
}
void initialization() {
    for (unsigned mode : {0, 1, 2}) {
        auto s = input(0x107450b0);
        Cpu(*s).put8(object.active(), mode == 2);
        check_return(suite, *s, initialize, [=](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            require(target == 0x10781230 && c.r(3) == 1 && c.r(4) == object.context(), "Init transport");
            descriptor(c);
            c.put32(c.r(4), mode ? 0x4242 : 0);
            return mode ? 0 : Word(-3167);
        });
    }
    for (int count : {0, 1, 2, 3}) {
        auto s = input(0x10745db0);
        Cpu c(*s);
        c.put16(object.capacity(), count);
        c.put32(slots, endpoint + 1);
        check_return(suite, *s, freeSlot, {});
    }
}
Word unexpected(Word target) {
    throw std::runtime_error("Unexpected service " + hex_address(target));
}
void release(Cpu c) {
    c.put32(c.r(4), 0);
}
void lifetime() {
    for (unsigned mode = 0; mode < 5; ++mode) {
        auto s = input(0x10744fc0);
        Cpu c(*s);
        c.set(4, mode == 1 || mode == 4 ? 0 : 3);
        c.put8(object.active(), 1);
        const Reply alloc = [=](State&, Word target, unsigned) -> Word {
            if (target == 0x107735f0) return mode < 2 ? slots : 0;
            switch (target) {
            case 0x10739890:
            case 0x10768810:
            case 0x1077b720:
            case 0x10769b60:
                return 0;
            default:
                return unexpected(target);
            }
        };
        // The original still clears the absent table if the alert returns.
        check_return(suite, *s, construct, alloc, mode == 2 ? 5 : 0, mode == 3);
    }
    for (unsigned count : {0, 1, 3}) {
        auto s = input(0x10745110);
        Cpu c(*s);
        c.put8(object.active(), count != 0);
        c.put16(object.capacity(), count);
        check_return(suite, *s, shutdown, [](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            switch (target) {
            case 0x107451a0:
                c.put32(slots + c.r(4) * 4, 0);
                break;
            case 0x107451f0:
                c.put32(object.listener(), 0);
                break;
            case 0x10745930:
                c.put32(object.datagram(), 0);
                break;
            case 0x107808e8:
                descriptor(c);
                break;
            default:
                return unexpected(target);
            }
            return 0;
        });
    }
    for (Word entry : {0x107451a0, 0x107451f0, 0x10745930})
        for (unsigned mode = 0; mode < 3; ++mode) {
            auto s = input(entry);
            Cpu c(*s);
            const Word slot = entry == 0x107451a0   ? slots + 4
                              : entry == 0x107451f0 ? object.listener()
                                                    : object.datagram();
            c.put32(slot, mode == 1 ? endpoint : 0);
            if (mode == 2) c.put32(object.base, 0);
            check_return(suite, *s,
                         entry == 0x107451a0   ? closePeer
                         : entry == 0x107451f0 ? closeListener
                                               : closeDiscovery,
                         [=](State& v, Word target, unsigned) -> Word {
                             Cpu c(v);
                             require(target == 0x10745d00 && c.r(4) == slot, "Close slot");
                             release(c);
                             return 0;
                         });
        }
    auto s = input(0x10745d00);
    Cpu(*s).set(4, slots + 4);
    check_return(suite, *s, disposeEndpoint, [](State& v, Word target, unsigned n) -> Word {
        Cpu c(v);
        descriptor(c);
        require(target == (n == 1 ? 0x10780870u : 0x10780888u) && c.r(3) == endpoint + n - 1, "Endpoint reload");
        c.put32(slots + 4, endpoint + 1);
        return Word(-1);
    });
}
void options() {
    for (bool pair : {false, true})
        for (unsigned mode = 0; mode < (pair ? 4u : 3u); ++mode) {
            auto s = input(pair ? 0x1074edf0 : 0x1074ed70);
            Cpu c(*s);
            c.set({{3, endpoint}, {4, 6}, {5, 8}, {6, pair ? buffer : 1}});
            c.put32(buffer, 1);
            c.put32(buffer + 4, -3);
            check_return(suite, *s, pair ? setOptionPair : setOption, [=](State& v, Word target, unsigned) -> Word {
                Cpu c(v);
                descriptor(c);
                if (target == 0x1077fc70) return mode == 3 ? 0 : buffer + 64;
                if (target == 0x1077fc58) {
                    require(c.r(3) == buffer + 64, "Option lifetime");
                    return 0;
                }
                require(target == 0x107811b8, "Option service");
                const Word option = c.u32(c.r(4) + 8);
                require(c.u32(c.r(5) + 8) == option && c.u32(option + 16) == 1 && (!pair || c.i32(option + 20) == -3),
                        "Option bytes");
                c.put32(option + 12, mode == 1 ? 7 : 32);
                return mode == 2 ? Word(-1) : 0;
            });
        }
    for (Word mode : {0u, 1u, 256u}) {
        for (Word fail = 0; fail <= (mode == 1 ? 5u : 7u); ++fail) {
            auto s = input(0x10745ba0);
            Cpu(*s).set({{4, buffer}, {5, mode}});
            check_return(suite, *s, openEndpoint, [=](State& v, Word target, unsigned n) -> Word {
                Cpu c(v);
                if (target == 0x10745d00) {
                    release(c);
                    return 0;
                }
                if (target == 0x1074ed70 || target == 0x1074edf0) return n == fail;
                descriptor(c);
                switch (target) {
                case 0x10781158:
                    return buffer + 4;
                case 0x10781170:
                    c.put32(c.r(6), fail == 1 || fail == 2);
                    return fail == 1 ? 0 : endpoint;
                case 0x10781188:
                case 0x107811a0:
                    return n == fail;
                default:
                    return unexpected(target);
                }
            });
        }
    }
}
enum class Failure { none, noTable, initialization, noSlot, open, bind, connect, listen, accept };
Reply services(Failure failure) {
    return [=](State& v, Word target, unsigned) -> Word {
        Cpu c(v);
        if (target >= 0x10780000) descriptor(c);
        switch (target) {
        case 0x10781230:
            c.put32(c.r(4), failure == Failure::initialization ? 0 : 0x4242);
            return failure == Failure::initialization;
        case 0x10745d00:
            release(c);
            return 0;
        case 0x10745930:
            c.put32(object.datagram(), 0);
            return 0;
        case 0x10745db0:
            return failure == Failure::noSlot ? Word(-1) : 2;
        case 0x10745ba0:
            return failure == Failure::open ? 0 : endpoint;
        case 0x107808b8:
            c.put16(c.r(3) + 2, c.r(4));
            c.put32(c.r(3) + 4, c.r(5));
            return 0;
        case 0x10781128:
            for (Word i = 0; i < c.r(4); ++i) c.put8(c.r(3) + i, 0);
            return 0;
        case 0x10781248:
            return failure == Failure::bind;
        case 0x10781278:
            return failure == Failure::connect;
        case 0x10781140:
            return failure == Failure::listen;
        case 0x107811d0:
            return failure == Failure::accept;
        case 0x1077b720:
            require(c.r(5) == buffer && c.r(6) == 6667, "Connect failure diagnostic");
            c.put8(c.r(3), 0);
            return 0;
        default:
            return unexpected(target);
        }
    };
}
void endpoints() {
    auto exercise = [](Word entry, Rewrite body, Failure failure, bool active = false) {
        auto s = input(entry);
        Cpu c(*s);
        c.set(4, 6667);
        if (failure == Failure::noTable) c.put32(object.base, 0);
        c.put8(object.active(), active);
        if (active || entry == 0x10745500) c.put32(object.listener(), endpoint + 1);
        c.put32(buffer, 0x0a000001);
        check_return(suite, *s, body, services(failure));
    };
    for (auto failure : {Failure::none, Failure::initialization, Failure::open, Failure::bind}) {
        exercise(0x10745220, listen, failure);
        exercise(0x10745360, connectPeer, failure);
        exercise(0x10745810, openDiscovery, failure);
    }
    exercise(0x10745220, listen, Failure::none, true);
    exercise(0x10745220, listen, Failure::noTable);
    exercise(0x10745360, connectPeer, Failure::noTable);
    exercise(0x10745360, connectPeer, Failure::noSlot);
    exercise(0x10745360, connectPeer, Failure::connect, true);
    exercise(0x10745810, openDiscovery, Failure::none, true);
    for (auto failure :
         {Failure::noTable, Failure::listen, Failure::open, Failure::accept, Failure::noSlot, Failure::none})
        exercise(0x10745500, acceptPeer, failure);
}

void streams() {
    for (bool reading : {false, true}) {
        auto entry = reading ? 0x10745710u : 0x10745610u;
        auto body = reading ? receiveStream : sendStream;
        for (int guard = 0; guard < 4; ++guard) {
            auto s = input(entry);
            Cpu c(*s);
            if (guard == 0) c.put32(object.base, 0);
            if (guard == 1) c.put32(slots + 4, 0);
            if (guard == 2) c.set(5, 0);
            if (guard == 3) c.set(6, 0);
            check_return(suite, *s, body, {});
        }
        for (Word mode = 0; mode < 7; ++mode) {
            auto s = input(entry);
            check_return(suite, *s, body, [=](State& v, Word target, unsigned n) -> Word {
                Cpu c(v);
                if (target == 0x10745d00) {
                    release(c);
                    return 0;
                }
                descriptor(c);
                if (reading && (target == 0x107811a0 || target == 0x10781218)) return 0;
                require(target == (reading ? 0x10781200u : 0x107808a0u), "Stream operation");
                if (mode == 0) return 0;
                if (mode == 1 || mode == 2) {
                    if (reading) {
                        if (mode == 2) return Word(-3162);
                        c.put32(c.r(4), 0x134578aa);
                        return 4;
                    }
                    if (mode == 1 && n == 1) return 2;
                    return c.r(5);
                }
                if (mode == 3) c.put32(object.base, 0);
                if (mode == 4) c.put32(slots + 4, 0);
                if (mode == 6 && !reading && n == 1) return 2;
                return Word(-77);
            });
        }
    }
}
void datagrams() {
    for (int mode = 0; mode < 5; ++mode) {
        auto s = input(0x10745960);
        Cpu c(*s);
        c.set({{4, mode == 0 ? 0 : buffer},
               {5, mode == 1 ? 0u : 13u},
               {6, 6667},
               {7, mode == 2 ? 0 : buffer + 128},
               {9, 1}});
        c.put32(buffer + 132, 0x0a000045);
        check_return(suite, *s, sendDatagram, [=](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            descriptor(c);
            if (target == 0x107808b8) {
                require(c.r(5) == (mode == 2 ? Word(-1) : 0x0a000045), "Datagram address");
                c.put32(c.r(3) + 4, c.r(5));
                return 0;
            }
            require(target == 0x107808d0 && c.u32(c.r(4) + 32) == buffer && c.u32(c.r(4) + 28) == 13, "Datagram data");
            return mode == 3;
        });
    }
    for (int mode = 0; mode < 5; ++mode) {
        auto s = input(0x10745a30);
        Cpu c(*s);
        c.set({{4, mode == 0 ? 0 : buffer},
               {5, mode == 1 ? 0u : 43u},
               {6, mode == 2 ? 0 : buffer + 128},
               {8, buffer + 256}});
        c.put16(buffer + 256, 0xaaaa);
        check_return(suite, *s, receiveDatagram, [=](State& v, Word target, unsigned) -> Word {
            Cpu c(v);
            descriptor(c);
            require(target == 0x107811e8, "Datagram read");
            if (mode == 3) return Word(-1);
            c.put32(c.u32(c.r(4) + 8) + 4, 0x0a000045);
            c.put32(c.r(4) + 28, 2);
            c.put16(c.u32(c.r(4) + 32), 0xeeee);
            return 0;
        });
    }
}
void addresses() {
    for (auto entry : {0x10745d50u, 0x10745d80u}) {
        auto s = input(entry);
        Cpu c(*s);
        c.set(4, buffer + 512);
        c.put32(buffer + 512, 0x0a000012);
        check_return(suite, *s, entry == 0x10745d50 ? parseAddress : printAddress,
                     [](State& v, Word target, unsigned) -> Word {
                         Cpu c(v);
                         descriptor(c);
                         if (target == 0x10781260)
                             c.put32(c.r(4), 0x0a000012);
                         else if (target == 0x10781110)
                             c.put16(c.r(4), 0x3100);
                         else
                             return unexpected(target);
                         return 0;
                     });
    }
    for (Word count : {0, 1, 3}) {
        auto s = input(0x10745b00);
        Cpu(*s).set(4, buffer + 256);
        check_return(suite, *s, listInterfaces, [=](State& v, Word target, unsigned n) -> Word {
            Cpu c(v);
            descriptor(c);
            require(target == 0x107810f8 && c.r(4) == n - 1, "Interface index");
            if (n > count) return Word(-1);
            c.put32(c.r(3), 0x0a000015 + n);
            c.put32(c.r(3) + 4, 0xffffff00);
            return 0;
        });
    }
    auto s = input(0x10745af0);
    check_return(suite, *s, allowAddress, {});
}
// Mutate valid record relationships and argument high bits. Use the
// production entry table so the same cases also check the binding order.
void variations() {
    constexpr Word seed = 0x54435031;
    std::mt19937 random(seed);
    constexpr std::array<Rewrite, tcpip::entries.size()> bodies{
#define CM_TCPIP_ENTRY(entry, body) tcpip::body,
#include "compat/tcpip/entries.inc"
#undef CM_TCPIP_ENTRY
    };
    for (unsigned trial = 0; trial < 6; ++trial) {
        const Word count = 2 + random() % 14, index = random() % count, size = 2 + random() % 254;
        const Word slot = slots + index * 4;
        const Word address = random(), number = 1 + random() % 65535;
        const Word chunk = 1 + random() % (size - 1);
        for (unsigned n = 0; n < bodies.size(); ++n) try {
                const Word entry = tcpip::entries[n];
                auto s = input(entry);
                Cpu c(*s);
                c.set(7, random());
                c.set(9, random());
                c.set(31, random());
                c.put16(object.capacity(), count);
                c.put8(object.active(), trial % 2);
                c.put32(object.context(), random());
                c.put32(object.listener(), endpoint + 9);
                c.put32(object.datagram(), endpoint + 10);
                for (Word i = 0; i < count; ++i) c.put32(slots + 4 * i, endpoint + i);
                c.put32(buffer, address);
                c.put32(buffer + 4, random());
                switch (entry) {
                case 0x10744fc0:
                    c.set(4, count);
                    break;
                case 0x107451a0:
                case 0x10745610:
                case 0x10745710:
                    c.set({{4, (random() & 0xffff0000u) | index}, {6, size}});
                    break;
                case 0x10745220:
                case 0x10745810:
                    c.set(4, number);
                    break;
                case 0x10745360:
                case 0x10745500:
                case 0x10745db0:
                    c.set(4, number);
                    c.put32(slot, 0);
                    break;
                case 0x10745960:
                    c.set({{4, buffer}, {5, size}, {6, number}, {7, buffer + 512}, {9, index}});
                    c.put32(buffer + 512 + index * 4, address);
                    break;
                case 0x10745a30:
                    c.set({{4, buffer}, {5, size}, {6, buffer + 512}, {8, buffer + 516}});
                    break;
                case 0x10745af0:
                case 0x10745d50:
                case 0x10745d80:
                case 0x10745b00:
                    c.set(4, buffer + 512);
                    c.put32(buffer + 512, address);
                    break;
                case 0x10745ba0:
                    c.set({{4, buffer}, {5, (random() & 0xffffff00u) | (trial % 2)}});
                    break;
                case 0x10745d00:
                    c.set(4, slot);
                    break;
                case 0x1074ed70:
                case 0x1074edf0:
                    c.set({{3, endpoint + index}, {4, 6}, {5, 8}, {6, entry == 0x1074ed70 ? address : buffer}});
                    break;
                }
                check_return(suite, *s, bodies[n], [=](State& v, Word target, unsigned) -> Word {
                    Cpu cpu(v);
                    if (target >= 0x1077fad8) descriptor(cpu);
                    switch (target) {
                    case 0x107735f0:
                        return slots;
                    case 0x107451a0:
                        cpu.put32(slots + 4 * cpu.r(4), 0);
                        return 0;
                    case 0x107451f0:
                        cpu.put32(object.listener(), 0);
                        return 0;
                    case 0x10745930:
                        cpu.put32(object.datagram(), 0);
                        return 0;
                    case 0x10745ba0:
                        return endpoint + index;
                    case 0x10745d00:
                        release(cpu);
                        return 0;
                    case 0x10745db0:
                        return index;
                    case 0x1074ed70:
                    case 0x1074edf0:
                        return 0;
                    case 0x1077fc70:
                        return buffer + 128;
                    case 0x1077fc58:
                    case 0x10780870:
                    case 0x10780888:
                    case 0x107808e8:
                    case 0x10781140:
                    case 0x10781188:
                    case 0x107811a0:
                    case 0x107811d0:
                    case 0x10781218:
                    case 0x10781248:
                    case 0x10781278:
                    case 0x107808d0:
                        return 0;
                    case 0x107808a0:
                        return std::min(cpu.r(5), chunk);
                    case 0x107808b8:
                        cpu.put32(cpu.r(3) + 4, cpu.r(5));
                        return 0;
                    case 0x107810f8:
                        if (cpu.r(4) >= count) return Word(-1);
                        cpu.put32(cpu.r(3), address + cpu.r(4));
                        cpu.put32(cpu.r(3) + 4, 0xffffff00);
                        return 0;
                    case 0x10781110:
                        cpu.put16(cpu.r(4), 0x4100);
                        return 0;
                    case 0x10781128:
                        for (Word i = 0; i < cpu.r(4); ++i) cpu.put8(cpu.r(3) + i, 0);
                        return 0;
                    case 0x10781158:
                        return buffer;
                    case 0x10781170:
                        cpu.put32(cpu.r(6), 0);
                        return endpoint;
                    case 0x107811b8:
                        cpu.put32(cpu.u32(cpu.r(5) + 8) + 12, 32);
                        return 0;
                    case 0x107811e8:
                        cpu.put32(cpu.u32(cpu.r(4) + 8) + 4, address);
                        cpu.put32(cpu.r(4) + 28, chunk);
                        return 0;
                    case 0x10781200:
                        cpu.put8(cpu.r(4), address);
                        return chunk;
                    case 0x10781230:
                        cpu.put32(cpu.r(4), address);
                        return 0;
                    case 0x10781260:
                        cpu.put32(cpu.r(4), address);
                        return 0;
                    default:
                        return unexpected(target);
                    }
                });
            } catch (const std::exception& e) {
                throw std::runtime_error("Seed " + hex_address(seed) + " trial " + std::to_string(trial) + " " +
                                         e.what());
            }
    }
}

bool possible(Word pc) {
    // The inlined initializers repeat the same active-byte test. Only a
    // zero byte reaches the second test, with the value still in r3.
    return pc != 0x10745260 && pc != 0x107453a4 && pc != 0x1074583c;
}
void report() {
    unsigned returns = 0, stops = 0, faults = 0;
    for (const auto& [entry, stats] : suite.totals) {
        const bool leaf = entry == 0x10745db0 || entry == 0x10745af0;
        require(stats.returned && stats.result_control && (leaf || stats.call_control),
                hex_address(entry) + " controls");
        returns += stats.returned;
        stops += stats.interrupted;
        faults += stats.faults;
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults "
                  << stats.faults << '\n';
    }
    auto counts = check_coverage("TCPIP.CPP", suite.totals, tcpip_shape, reachable, possible);
    require(counts == CoverageTotals{23, 955, 955, 82, 161, 69} && stops == 1 && faults == 1,
            "Missing transport routines");
    std::cout << returns << " matching returns, " << stops << " interrupted call, " << faults << " matching fault\n";
}
} // namespace cm::checks::transport
int main() try {
    using namespace cm::checks::transport;
    initialization();
    lifetime();
    options();
    endpoints();
    streams();
    datagrams();
    addresses();
    variations();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

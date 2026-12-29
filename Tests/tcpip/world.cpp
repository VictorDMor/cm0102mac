#include "tcpip_adapter.hpp"
#include "network_adapter.hpp"
#include "match_replay.hpp"
#include "runtime_lifecycle_adapter.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::transport {
using namespace cm::checks::isolated;
using guest::Cpu;

// Two guest sessions share only this simulated transport. Let the real
// descriptors, allocators, packet framing and option routines run.
struct Cable final : RuntimeLifecycleBoundaryObserver {
    std::vector<std::string> imports;
    std::vector<std::uint8_t> datagram, stream;
    std::set<Word> open;
    Word next = 0x4510;
    static constexpr Word address = 0x0a000001;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool, bool) override {}
    static void text(Cpu c, Word at, std::string_view value) {
        for (char ch : value) c.put8(at++, ch);
        c.put8(at, 0);
    }
    bool import_fixture(State& s, const char* name) override {
        std::string_view service(name);
        constexpr std::string_view prefix = "Apple;Carbon;Networking::";
        if (!service.starts_with(prefix)) return false;
        service.remove_prefix(prefix.size());
        imports.emplace_back(service);
        Cpu c(s);
        const Word handle = c.r(3), data = c.r(4);
        Word result = 0;
        if (service == "InitOpenTransportInContext")
            c.put32(data, ++next);
        else if (service == "OTCreateConfiguration")
            result = ++next;
        else if (service == "OTOpenEndpointInContext") {
            c.put32(c.r(6), 0);
            result = ++next;
            open.insert(result);
        } else if (service == "OTInitInetAddress") {
            c.put16(handle + 2, data);
            c.put32(handle + 4, c.r(5));
        } else if (service == "OTInetGetInterfaceInfo") {
            if (data)
                result = Word(-1);
            else {
                c.put32(handle, address);
                c.put32(handle + 4, 0xffffff00);
            }
        } else if (service == "OTInetHostToString")
            text(c, data, "10.0.0.1");
        else if (service == "OTInetStringToHost")
            c.put32(data, address);
        else if (service == "OTMemzero") {
            for (Word i = 0; i < data; ++i) c.put8(handle + i, 0);
        } else if (service == "OTOptionManagement") {
            const Word option = c.u32(data + 8);
            require(open.contains(handle) && c.u32(option) == c.u32(data + 4), "Option on unopened endpoint");
            c.put32(option + 12, 32);
        } else if (service == "OTSndUData") {
            datagram = s.memory.copy_out(c.u32(data + 32), c.u32(data + 28));
        } else if (service == "OTRcvUData") {
            if (datagram.empty())
                result = Word(-3162);
            else {
                require(datagram.size() <= c.u32(data + 24), "Short discovery buffer");
                c.put32(c.u32(data + 8) + 4, address);
                s.memory.copy_in(c.u32(data + 32), datagram);
                c.put32(data + 28, Word(datagram.size()));
                datagram.clear();
            }
        } else if (service == "OTSnd") {
            require(open.contains(handle), "Send on closed endpoint");
            result = std::min(Word(2), c.r(5));
            const auto part = s.memory.copy_out(data, result);
            stream.insert(stream.end(), part.begin(), part.end());
        } else if (service == "OTRcv") {
            require(open.contains(handle), "Receive on closed endpoint");
            if (stream.empty())
                result = Word(-3162);
            else {
                result = std::min({Word(3), Word(stream.size()), c.r(5)});
                for (Word i = 0; i < result; ++i) c.put8(data + i, stream[i]);
                stream.erase(stream.begin(), stream.begin() + result);
            }
        } else if (service == "OTCloseProvider") {
            if (handle) require(open.erase(handle) == 1, "Double close");
        } else if (service != "OTUnbind" && service != "CloseOpenTransportInContext") {
            require(service == "OTSetSynchronous" || service == "OTSetNonBlocking" || service == "OTSetBlocking" ||
                        service == "OTListen" || service == "OTAccept" || service == "OTBind" || service == "OTConnect",
                    "Unexpected network import " + std::string(service));
            require(open.contains(handle), "Closed provider");
        }
        c.set(3, result);
        c.finish();
        return true;
    }
};
struct World {
    Cable cable;
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& d = tcpip_diagnostics(*state);
        d.original = original;
        if (watch) d.observer = &trace;
        network_diagnostics(*state).original = original;
        state->runtime_lifecycle_observer = &cable;
        state->budget = state->executed + 5000000;
    }
    void invoke(Word pc, std::initializer_list<Word> arguments) {
        guest::Cpu c(*state);
        const auto top = c.sp();
        unsigned i = 3;
        for (auto argument : arguments) c.set(i++, argument);
        c.set_lr(return_sentinel);
        state->pc = pc;
        if (observed)
            run_until(*state, return_sentinel);
        else
            run_owner_until(*state, return_sentinel);
        require(c.sp() == top && c.r(2) == toc && state->pc == return_sentinel && !state->dispatch_scope &&
                    !state->native_scope,
                "Unbalanced return " + hex_address(pc));
    }
};

void exercise(State& initial) {
    constexpr Word host = world_scratch, client = host + 0xd0000, ready = client + 0xd0000;
    constexpr Word name = ready + 32, address = ready + 128, payload = ready + 256, received = ready + 512,
                   sender = received + 128;
    map_world_scratch(initial, host, 0x1b0000);
    Cpu c(initial);
    c.set(2, toc);
    Cable::text(c, name, "Friendly");
    Cable::text(c, payload, "hello");
    World original(initial, true, true), observed(initial, false, true), live(initial, false, false);
    auto invoke = [&](Word pc, std::initializer_list<Word> args) {
        original.invoke(pc, args);
        for (auto* next : {&observed, &live}) {
            next->invoke(pc, args);
            abi(original.state->registers, next->state->registers, pc, false, hex_address(pc));
            const auto& cable = next->cable;
            require(cable.imports == original.cable.imports && cable.open == original.cable.open &&
                        cable.stream == original.cable.stream && cable.datagram == original.cable.datagram,
                    "Transport effects at " + hex_address(pc));
        }
    };
    invoke(0x10739f70, {host, ready, 0, 0});
    invoke(0x10739f70, {client, ready + 1, 0, 0});
    for (auto* world : {&original, &observed, &live})
        require(world->state->memory.read<2>(ready) == 0x0101, "Host and client initialization");
    invoke(0x1073a220, {client, address});
    invoke(0x1073a2a0, {host, 0, name});
    invoke(0x1073a7f0, {client, received, sender});
    invoke(0x1073a2a0, {client, 1, address});
    invoke(0x1073a7f0, {host, received, sender});
    invoke(0x1073a4c0, {host, payload, 5, 1});
    require(original.cable.stream == std::vector<std::uint8_t>{5, 0, 0, 0, 'h', 'e', 'l', 'l', 'o'}, "Partial writes");
    invoke(0x1073a7f0, {client, received, sender});
    for (auto* world : {&original, &observed, &live}) {
        const auto& bytes = world->state->memory;
        require(world->cable.stream.empty() && bytes.read<2>(sender) == 1 &&
                    bytes.copy_out(received, 5) == std::vector<std::uint8_t>{'h', 'e', 'l', 'l', 'o'},
                "Framed read");
    }
    invoke(0x1073a120, {client, 0});
    invoke(0x1073a120, {host, 0});
    const auto& ref = *original.state;
    require(original.cable.open.empty(), "Endpoint leak");
    for (auto n : tcpip_diagnostics(ref).original_calls) require(n > 0, "Missing transport call");
    for (auto* next : {&observed, &live}) {
        const auto& s = *next->state;
        compare_family(tcpip_diagnostics(ref), tcpip_diagnostics(s), "Transport");
        compare_family(network_diagnostics(ref), network_diagnostics(s), "Sessions");
        memory(ref, s, "Transport session");
    }
    require(original.trace.events.size() == observed.trace.events.size() && !observed.trace.events.empty(),
            "Transport trace size");
    for (unsigned i = 0; i < observed.trace.events.size(); ++i) {
        const auto& a = original.trace.events[i];
        const auto& b = observed.trace.events[i];
        require(a.pc == b.pc && a.enter == b.enter && a.entry == b.entry, "Transport trace order");
        abi(a.registers, b.registers, a.entry, a.enter, hex_address(a.entry));
    }
}
} // namespace cm::checks::transport
int main(int argc, char** argv) try {
    using namespace cm::checks::transport;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

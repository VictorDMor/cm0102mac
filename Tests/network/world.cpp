#include "network_adapter.hpp"
#include "utility_object_adapter.hpp"
#include "match_replay.hpp"
#include "runtime_lifecycle_adapter.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::net {
using namespace cm::checks::isolated;
// Keep guest TCP/IP, memory management and the import glue live. Only
// emulate unavailable Open Transport services, never open a real endpoint.
struct Offline : RuntimeLifecycleBoundaryObserver {
    std::vector<std::string> imports;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        std::string_view service(name);
        if (!service.starts_with("Apple;Carbon;Networking::")) return false;
        imports.emplace_back(service);
        guest::Cpu c(s);
        if (service.ends_with("::InitOpenTransportInContext"))
            c.put32(c.r(4), 0);
        else
            require(service.ends_with("::OTInetGetInterfaceInfo") || service.ends_with("::OTRcvUData"),
                    std::string("Unexpected network import ") + name);
        c.set(3, Word(-3167));
        c.finish();
        return true;
    }
};
struct World {
    Offline offline;
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& d = network_diagnostics(*state);
        d.original = original;
        if (watch) d.observer = &trace;
        auto& objects = utility_object_diagnostics(*state);
        objects.entry_original[5] = objects.entry_original[6] = original;
        state->runtime_lifecycle_observer = &offline;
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
    constexpr Word session = world_scratch, buffer = session + 0xd0000, ready = buffer + 32;
    map_world_scratch(initial, session, 0xe0000);
    guest::Cpu c(initial);
    c.set(2, toc);
    World original(initial, true, true), observed(initial, false, true), live(initial, false, false);
    auto invoke = [&](Word pc, std::initializer_list<Word> args) {
        original.invoke(pc, args);
        for (auto* next : {&observed, &live}) {
            next->invoke(pc, args);
            abi(original.state->registers, next->state->registers, pc, false, hex_address(pc));
        }
    };
    invoke(0x1073ae10, {buffer, 256});
    invoke(0x10739f70, {session, ready, 0, 0});
    invoke(0x1073a220, {session, ready + 4});
    invoke(0x1073a2a0, {session, 1, ready + 4});
    invoke(0x1073a480, {session, 0});
    invoke(0x1073a4c0, {session, ready + 4, 123, 0});
    invoke(0x1073a7f0, {session, ready + 4, ready + 260});
    invoke(0x1073a120, {session, 0});
    invoke(0x1073a0c0, {buffer + 0x400, 0});
    invoke(0x1073aee0, {buffer, 0});
    const auto& ref = *original.state;
    for (auto* next : {&observed, &live}) {
        const auto& s = *next->state;
        compare_family(network_diagnostics(ref), network_diagnostics(s), "Network");
        for (auto visits : network_diagnostics(ref).original_calls) require(visits == 1, "Missed session entry");
        const auto& objects = utility_object_diagnostics(s);
        for (unsigned i : {5, 6})
            require(utility_object_diagnostics(ref).original_calls[i] == 1 && objects.calls[i] == objects.returns[i] &&
                        !objects.original_calls[i] &&
                        (match_pc_profile_enabled() ? objects.profile_original_calls[i] : objects.calls[i]) == 1,
                    "Shared network buffers");
        require(next->offline.imports == original.offline.imports && original.offline.imports.size() == 4,
                "Offline imports");
        require(!s.memory.read<1>(ready) && !s.memory.read<4>(buffer), "Offline cleanup");
        memory(ref, s, "Network session");
    }
    require(original.trace.events.size() == observed.trace.events.size() && !observed.trace.events.empty(),
            "Network trace size");
    for (unsigned i = 0; i < observed.trace.events.size(); ++i) {
        const auto& a = original.trace.events[i];
        const auto& b = observed.trace.events[i];
        require(a.pc == b.pc && a.enter == b.enter && a.entry == b.entry, "Network trace order");
        abi(a.registers, b.registers, a.entry, a.enter, hex_address(a.entry));
    }
}
} // namespace cm::checks::net
int main(int argc, char** argv) try {
    using namespace cm::checks::net;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

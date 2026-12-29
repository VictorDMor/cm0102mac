#include "match_day_adapter.hpp"
#include "match_engine_adapter.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::day {
using namespace cm::checks::isolated;
struct World {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& day = match_day_diagnostics(*state);
        day.original = original;
        if (watch) day.observer = &trace;
        auto& engine = match_engine_diagnostics(*state);
        engine.entry_original[0] = engine.entry_original[1] = original;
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
    constexpr Word queue = world_scratch, rows = queue + 256, club = rows + 256;
    map_world_scratch(initial, queue, 4096);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(queue + 28, rows);
    c.put32(queue + 36, 2);
    c.put32(queue + 48, -1);
    c.put32(rows + 32, club);
    c.put8(rows + 71, 254);
    c.put8(rows + 108 + 71, 254);
    c.put8(rows + 108 + 4, 1);
    World original(initial, true, true), observed(initial, false, true), live(initial, false, false);
    auto invoke = [&](Word pc, std::initializer_list<Word> args) {
        original.invoke(pc, args);
        for (auto* next : {&observed, &live}) {
            next->invoke(pc, args);
            abi(original.state->registers, next->state->registers, pc, false, hex_address(pc));
        }
    };
    invoke(0x101cd250, {queue, club, 0});
    invoke(0x101ce280, {rows, rows + 108});
    invoke(0x101ce350, {990, 1});
    // No active viewer. The watched owner must reach the background
    // owner through the real dispatcher, without a scripted dependency.
    invoke(0x101ccdb0, {queue, 0});
    invoke(0x101cd350, {queue});
    for (int bound : {1, -65535, 65536, 2147483647}) invoke(0x101cf8b0, {Word(bound)});
    const auto& ref = *original.state;
    for (auto* next : {&observed, &live}) {
        const auto& s = *next->state;
        compare_family(match_day_diagnostics(ref), match_day_diagnostics(s), "Match day");
        const auto& engine = match_engine_diagnostics(s);
        for (unsigned i : {0, 1}) {
            require(match_engine_diagnostics(ref).original_calls[i] == 1 && engine.calls[i] == engine.returns[i] &&
                        !engine.original_calls[i] &&
                        (match_pc_profile_enabled() ? engine.profile_original_calls[i] : engine.calls[i]) == 1,
                    "Nested match advancement route");
        }
        require(guest::Cpu(*next->state).u32(queue + 48) == Word(-2), "End of day");
        memory(ref, s, "Day queue and random pool");
    }
    require(original.trace.events.size() == observed.trace.events.size() && !observed.trace.events.empty(),
            "Day trace size");
    for (unsigned i = 0; i < observed.trace.events.size(); ++i) {
        const auto& a = original.trace.events[i];
        const auto& b = observed.trace.events[i];
        require(a.pc == b.pc && a.enter == b.enter && a.entry == b.entry, "Day trace order");
        abi(a.registers, b.registers, a.entry, a.enter, hex_address(a.entry));
    }
}
} // namespace cm::checks::day
int main(int argc, char** argv) try {
    using namespace cm::checks::day;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

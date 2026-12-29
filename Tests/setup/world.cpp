#include "setup_adapter.hpp"
#include "compat/key_nation/calendar.hpp"
#include "compat/setup/bindings.hpp"
#include "match_replay.hpp"
#include "routine_check.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"

namespace cm::checks::setup_checks {
using namespace cm::checks::isolated;
using guest::Cpu;
using key_nation::Calendar;
using setup::Row;

constexpr Word registration = 0x10498ef0;
const auto dependencies = [] {
    std::set<Word> targets{registration};
    for (const auto& row : setup::bindings)
        for (const auto& object : row.objects)
            if (object.constructor) targets.insert(object.constructor);
    return targets;
}();

using Calls = std::vector<std::array<Word, 5>>;
thread_local Calls* active = nullptr;

// Keep the real calendar descriptors, dates, competition definitions and heap.
// Stop at the external competition constructors (some open files). Publish
// the definition pointer used by the index, then stop at final registration.
bool intercept(State& s) {
    if (!dependencies.contains(s.pc)) return false;
    Cpu c(s);
    active->push_back({s.pc, c.lr(), c.r(3), c.r(4), c.r(5)});
    if (s.pc != registration) c.put32(c.r(3) + 4, c.r(5));
    c.finish();
    return true;
}

struct World {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    Calls calls;
    World(State& initial, bool original, bool observe)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()) {
        auto& d = setup_diagnostics(*state);
        d.original = original;
        if (observe) d.observer = &trace;
        state->budget = state->executed + 50000000;
    }
    void invoke(Word pc) {
        Cpu c(*state);
        const Word top = c.sp();
        c.set_lr(return_sentinel);
        state->pc = pc;
        // Generated direct calls must also reach the probe at these boundaries.
        RoutineChecker filter([](Word entry) { return !dependencies.contains(entry); }, 0, 0);
        Scope<RoutineChecker> selection(routine_checker, trace.generated ? &filter : nullptr);
        Scope<Calls> context(active, &calls);
        Scope<bool(State&)> watch(dispatch_probe, intercept);
        run_until(*state, return_sentinel);
        require(c.sp() == top && c.r(2) == toc && state->pc == return_sentinel && !state->dispatch_scope &&
                    !state->native_scope,
                "Unbalanced return " + hex_address(pc));
    }
};

Word row(Cpu& c, unsigned i) {
    return c.toc(key_nation::slot::table) + Calendar::bytes * i;
}

void checkIndex(World& world) {
    Cpu c(*world.state);
    const Word table = c.u32(c.toc(-0x7b5c)), count = c.u32(c.toc(-0x7b60));
    require(table && count && world.calls.back()[0] == registration, "Missing index registration");
    std::map<Word, Word> expected;
    for (unsigned i = 0; i < std::size(setup::bindings); ++i) {
        const auto at = row(c, i), list = c.u32(at + Calendar::list);
        for (Word j = 0; j < c.u32(at + Calendar::competitions); ++j) {
            const Word object = c.u32(list + j * 4);
            if (!object) continue;
            const Word id = c.u32(c.u32(object + 4));
            require(id < count, "Invalid competition ID");
            expected[id] = object;
        }
    }
    require(!expected.empty(), "Empty index");
    for (Word id = 0; id < count; ++id)
        require(c.u32(table + 4 * id) == expected[id], "Index mismatch " + std::to_string(id));
}

void exercise(State& initial, bool extended) {
    World original(initial, true, true), observed(initial, false, true), live(initial, false, false);
    auto invoke = [&](Word pc) {
        original.invoke(pc);
        for (auto* next : {&observed, &live}) {
            next->invoke(pc);
            abi(original.state->registers, next->state->registers, pc, false, hex_address(pc));
            require(next->calls == original.calls, "External calls at " + hex_address(pc));
        }
    };
    invoke(0x10190180);
    for (auto* world : {&original, &observed, &live}) {
        Cpu c(*world->state);
        for (unsigned i = 0; i < std::size(setup::bindings); ++i) {
            const Word at = row(c, i), nation = c.u32(at);
            require(c.u32(c.u32(at + Calendar::setup)) == setup::entries[i], "Calendar descriptor");
            if (i >= unsigned(Row::argentina)) {
                require(nation, "Missing nation");
                c.put8(nation + 0x120, extended ? 6 : 2);
            }
        }
    }
    invoke(0x10191cd0);
    Cpu c(*original.state);
    require(c.i16(row(c, unsigned(Row::argentina)) + 0x34) == 23 &&
                c.u32(row(c, unsigned(Row::brazil)) + Calendar::competitions) == 17 &&
                c.u32(row(c, unsigned(Row::england)) + Calendar::competitions) == (extended ? 10u : 8u),
            "Season setup");
    require(original.calls.size() == (extended ? 167u : 158u), "Constructor count");
    std::cout << (extended ? "Extended" : "Standard") << " divisions, constructors " << original.calls.size()
              << '\n';
    invoke(0x10354cb0);
    for (auto* world : {&original, &observed, &live})
        checkIndex(*world);
    const auto& ref = *original.state;
    for (auto* next : {&observed, &live})
        memory(ref, *next->state, "Competition index");
    invoke(0x10354e60);
    require(!c.u32(c.toc(-0x7b5c)) && !c.u32(c.toc(-0x7b60)), "Index release");
    invoke(0x10354e60);
    for (auto n : setup_diagnostics(ref).original_calls)
        require(n > 0, "Missing setup call");
    for (auto* next : {&observed, &live}) {
        const auto& s = *next->state;
        compare_family(setup_diagnostics(ref), setup_diagnostics(s), "Competition setup");
        memory(ref, s, "Competition cleanup");
    }
    require(original.trace.events.size() == observed.trace.events.size() && !observed.trace.events.empty(),
            "Setup trace size");
    for (unsigned i = 0; i < observed.trace.events.size(); ++i) {
        const auto& a = original.trace.events[i];
        const auto& b = observed.trace.events[i];
        require(a.pc == b.pc && a.enter == b.enter && a.entry == b.entry, "Setup trace order");
        abi(a.registers, b.registers, a.entry, a.enter, hex_address(a.entry));
    }
}
} // namespace cm::checks::setup_checks

int main(int argc, char** argv) try {
    using namespace cm::checks::setup_checks;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    Cpu(*state).set(2, toc);
    exercise(*state, false);
    exercise(*state, true);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

#include "area_adapter.hpp"
#include "guio_adapter.hpp"
#include "display_detail.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::screen {
using namespace cm::checks::isolated;

struct World {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& areas = area_diagnostics(*state);
        auto& controls = guio_diagnostics(*state);
        areas.original = controls.original = original;
        if (watch) areas.observer = controls.observer = &trace;
        state->budget = state->executed+50000000;
    }
    void invoke(Word entry, std::initializer_list<Word> args, std::initializer_list<Word> spill) {
        guest::Cpu c(*state);
        const Word stackTop = c.sp();
        unsigned i = 3;
        for (Word value : args) c.set(i++, value);
        Word next = stackTop+0x38;
        for (Word value : spill) {
            c.put32(next, value);
            next += 4;
        }
        c.set_lr(return_sentinel);
        state->pc = entry;
        if (observed) run_until(*state, return_sentinel);
        else run_owner_until(*state, return_sentinel);
        require(state->pc == return_sentinel && c.sp() == stackTop && c.r(2) == toc &&
                !state->dispatch_scope && !state->native_scope, "Unbalanced screen return " + hex_address(entry));
    }

    void compare(const World& actual, const std::string& phase) const {
        const auto& a = *state;
        const auto& b = *actual.state;
        compare_family(area_diagnostics(a), area_diagnostics(b), phase + " AREA");
        compare_family(guio_diagnostics(a), guio_diagnostics(b), phase + " GUIO");
        if (actual.observed) {
            const auto& calls = actual.trace.events;
            require(!calls.empty() && calls.size() == trace.events.size(), phase + " trace size");
            for (unsigned i = 0; i < calls.size(); ++i) {
                const auto& ref = trace.events[i];
                const auto& got = calls[i];
                require(ref.entry == got.entry && ref.enter == got.enter && ref.pc == got.pc, phase + " trace order");
                abi(ref.registers, got.registers, ref.entry, ref.enter, phase + " " + hex_address(ref.entry));
            }
        }
        require(a.rng_calls == b.rng_calls && b.rng_calls == decltype(b.rng_calls){} &&
                a.rng_original_calls == b.rng_original_calls && b.rng_original_calls == decltype(b.rng_original_calls){},
                phase + " unexpected random draw");
        memory(a, b, phase);
    }
};

void exercise(State& initial) {
    constexpr Word root = world_scratch, controls = root+0x3000, label = root+0x5000, out = label+0x100;
    constexpr Word menu = root + display::table::area_size;
    map_world_scratch(initial, root, 0x10000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(toc-0x7bb0, root+0x6000);
    c.put32(root+0x6024, out+0x100-0x12a940);
    c.put32(label, 0x426f7800);
    World original(initial, true, true), observed(initial, false, true), production(initial, false, false);
    const auto invoke = [&](Word entry, std::initializer_list<Word> args, std::initializer_list<Word> spill = {}) {
        original.invoke(entry, args, spill);
        for (auto* target : {&observed, &production}) {
            target->invoke(entry, args, spill);
            abi(original.state->registers, target->state->registers, entry, false, hex_address(entry));
            if (entry == 0x107144c0) {
                require(guest::Cpu(*original.state).r(11) == guest::Cpu(*target->state).r(11),
                        "Insertion cursor left for the grid builder");
            }
        }
    };
    const auto compare = [&](const char* phase) {
        original.compare(observed, phase);
        original.compare(production, phase);
    };
    guest::Cpu current(*production.state);
    invoke(0x10713d10, {root, root, controls, 0, 10, 50, 312, 260}, {2, 0, 3, 0, 0, 0x1f, 0xffff});
    invoke(0x10713d10, {menu, root, controls, 1, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0, 0});
    constexpr Word rows[]{0, 5, 0, 2};
    for (Word i = 0; i < 4; ++i) {
        const Word at = controls+i*display::table::guio_size;
        invoke(0x10725a00, {at, root, controls, i, 0, 0, 0, 0},
               {0, i%2, rows[i], 0, 0xf800, 0x7e0, 0, 1, 0x1f, label, 0, 0, 0, 0});
        invoke(0x107144c0, {root, i});
    }
    require(current.u16(root+0xb74) == 4 && current.u16(root+0x214) == 2 &&
            current.u16(root+0x218) == 1, "Unstable row order");
    compare("Construction");
    invoke(0x107145f0, {root, 2});
    invoke(0x10714630, {root});
    invoke(0x107145b0, {root});
    require(current.r(3) == 2 && current.u8(root+0xbef), "Scroll selection");
    invoke(0x10714ef0, {root, 13, 49});
    invoke(0x10714630, {menu});
    invoke(0x10714c30, {menu, out, out+4});
    invoke(0x10726710, {controls});
    require(current.u16(root+0x210) == 0, "Selection");
    invoke(0x107267e0, {controls});
    invoke(0x107268c0, {controls, label+1, 0});
    require(current.u16(root+0x210) == 0xffff && current.u8(controls+0x78) == 'o', "Restored control");
    invoke(0x10715650, {root, 1});
    invoke(0x10726ae0, {controls, 1, 7});
    require(current.u16(controls+0x6a) == current.u16(controls+0x70) &&
            current.u16(controls+0x6c) == current.u16(controls+0x70), "Multi-field colour conversion");
    compare("Placement, highlight and colours");
    invoke(0x107145f0, {root, 0});
    invoke(0x10714630, {root});
    invoke(0x10714000, {root});
    invoke(0x10726a50, {controls});
    invoke(0x10714440, {root});
    compare("Recursive close and release");
    const auto& calls = area_diagnostics(*original.state).original_calls;
    require(calls.at(area::Index::find(0x10714000)) == 2 && calls.at(area::Index::find(0x10714a90)) == 2,
            "Nested area routing");
    std::cout << "Screen objects: " << original.trace.events.size()/2 << " calls on each route\n";
    current.put8(root, current.u8(root)^1);
    try { original.compare(production, "Corrupt"); }
    catch (const std::runtime_error& e) {
        if (std::string(e.what()) == "Corrupt memory at " + hex_address(root)) return;
        throw;
    }
    throw std::runtime_error("Missed panel mutation");
}
} // namespace cm::checks::screen

int main(int argc, char** argv) try {
    using namespace cm::checks::screen;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

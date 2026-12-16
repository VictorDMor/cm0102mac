// Test real generated bl sites as well as entry dispatch. No simulation,
// synthetic answers to other modules or installed application are needed.
#include "support/match_event_input.hpp"
#include "match_event_adapter.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"

namespace {
using namespace cm::aot;
using namespace cm::checks::event_fixture;
using namespace cm::semantic_io_checks;
constexpr std::uint32_t callers[] = {
    0x1020135c, 0x10200b70, 0x1020128c, 0x101ffef0, 0x102002e4, 0x10201310, 0x10201cac
};
static_assert(std::size(callers) + match_event::first_owner == match_event::entries.size());

void check_shared_helpers() {
    for (unsigned i = 0; i < match_event::first_owner; ++i) {
        auto state = seed(i);
        state->pc = return_sentinel;
        const Image before(*state);
        auto& d = match_event_diagnostics(*state);
        const auto entry = match_event::entries[i];
        require(!try_modern_match_event(*state, entry) && !d.calls[i] &&
                !d.original_calls[i] && !d.profile_original_calls[i],
                "Event adapter claimed a MATCH_ENG helper");
        before.compare(*state, hex_address(entry) + " changed on decline");
    }
}

// Exercise the direct owner path and the diagnostic dispatch path with
// the same nested actor comparison. The observer alters only the return
// boundary, after the callee has completed.
struct ChildReturn : MatchEventBoundaryObserver {
    enum class Mode { observe, redirect, damage };
    Mode mode;
    unsigned seen = 0;
    explicit ChildReturn(Mode mode) : mode(mode) {}
    void enter(const State&, std::uint32_t, bool) override {}
    void leave(State& s, std::uint32_t entry, bool original, MatchEventOutcome outcome) override {
        if (entry != match_event::entries[5]) return;
        require(!original && outcome == MatchEventOutcome::returned, "Unexpected child exit");
        ++seen;
        if (mode == Mode::redirect) s.pc = 0x102065e0; // empty callback, blr
        if (mode == Mode::damage) s.wr<4>(4, s.r<4>(4) + 4);
    }
};

unsigned observed_child = 0;
bool observe_entry(State& s) {
    if (s.pc == match_event::entries[5]) ++observed_child;
    return false;
}

void check_nested_call() {
    using enum ChildReturn::Mode;
    const auto transition = [] {
        auto state = seed(4);
        state->wr<4>(20, 0);
        state->memory.write<2>(queue + 0x30, 0x2111);
        state->memory.write<2>(packet, 0x1f46);
        return state;
    };
    auto reference = transition();
    match_event_diagnostics(*reference).original = true;
    run_until(*reference, return_sentinel);
    const Image expected(*reference);
    for (auto mode : {observe, redirect, damage}) {
        auto state = transition();
        ChildReturn observer(mode);
        auto& d = match_event_diagnostics(*state);
        d.observer = &observer;
        struct ResetProbe {
            decltype(dispatch_probe) previous = dispatch_probe;
            ~ResetProbe() { dispatch_probe = previous; }
        } reset;
        if (mode == observe) dispatch_probe = observe_entry;
        bool stopped = false;
        try { run_until(*state, return_sentinel); }
        catch (const std::logic_error& error) {
            if (mode != damage ||
                std::string_view(error.what()) != "Native call returned on a different stack: 0x10201080") throw;
            stopped = true;
        }
        d.observer = nullptr;
        require(observer.seen == 1 && d.calls[4] == 1 && d.returns[5] == 1 &&
                stopped == (mode == damage) && d.faults[4] == unsigned(stopped), "Nested event route");
        if (!stopped) expected.compare(*state, "Nested event return");
    }
    require(observed_child == 1, "Nested comparison bypassed the active dispatch probe");

    // Select only the parent. Its child must use the original page even
    // when a direct implementation of that child is available.
    const auto root = match_event::entries[4];
    RoutineChecker checker([=](std::uint32_t entry) { return entry == root; }, 1, 1);
    checker.strict_volatile = checker.compare_f1 = true;
    auto selected = transition();
    struct ResetChecker {
        RoutineChecker* previous = routine_checker;
        ~ResetChecker() { routine_checker = previous; }
    } reset;
    routine_checker = &checker;
    run_until(*selected, return_sentinel);
    const auto& d = match_event_diagnostics(*selected);
    require(d.returns[4] == 1 && !d.calls[5] && checker.totals().size() == 1 &&
            checker.totals().at(root).checked == 1 && !checker.differences(), "Parent-only selection");
    expected.compare(*selected, "Nested original return");
}

std::unique_ptr<State> input(unsigned index, std::uint32_t caller) {
    auto state = seed(index);
    // Select returning paths with no generated dependency. An unhooked
    // entry cannot pass even if some instruction happens to be a no-op.
    if (index == 4) state->wr<4>(20, 0);
    if (index == 7) state->memory.write<1>(match + 0x7929, 2);
    if (caller) state->pc = caller;
    return state;
}

void probe(unsigned index, std::uint32_t caller, bool profile) {
    const auto entry = match_event::entries[index];
    const auto label = hex_address(entry) + " from " + hex_address(caller);
    const auto back = caller ? caller + 4 : return_sentinel;
    const auto budget = caller ? 1u : 0u;
    auto reference = input(index, caller);
    auto& original = match_event_diagnostics(*reference);
    original.original = true;
    run_until(*reference, back);
    require(original.original_calls[index] == 1 && !original.calls[index] &&
            reference->executed > budget, label + " expected original call");

    auto state = input(index, caller);
    auto& diagnostics = match_event_diagnostics(*state);
    if (!profile) state->budget = budget;
    run_until(*state, back);
    if (profile) {
        require(diagnostics.profile_original_calls[index] == 1 && !diagnostics.calls[index] &&
                state->executed == reference->executed, label + " missing profile route");
    } else {
        require(diagnostics.calls[index] == 1 && diagnostics.returns[index] == 1 &&
                !diagnostics.original_calls[index] && !diagnostics.profile_original_calls[index] &&
                state->executed == budget, label + " missing C++ return");
    }
    require(state->pc == back && state->r<4>(4) == stack, label + " incorrect return");
    const Image expected(*reference);
    expected.compare(*state, label);

    auto control = input(index, caller);
    auto& forced = match_event_diagnostics(*control);
    forced.entry_original[index] = true;
    control->budget = budget;
    try { run_until(*control, back); }
    catch (const std::runtime_error& error) {
        if (std::string_view(error.what()) != "Native instruction budget exhausted") throw;
        require(control->pc == entry && control->executed == budget + 1 &&
                control->r<4>(4128) == back && forced.original_calls[index] == 1 &&
                !forced.calls[index], label + " incorrect original stop");
        return;
    }
    throw std::runtime_error(label + " expected stop at first generated instruction");
}
} // namespace

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile mode");
    check_shared_helpers();
    if (!profile) check_nested_call();
    for (unsigned i = 0; i < std::size(callers); ++i) {
        probe(i + match_event::first_owner, 0, profile);
        probe(i + match_event::first_owner, callers[i], profile);
    }
    std::cout << "7 event entries, 5 cross-page and 2 same-page calls, 14 original controls, "
              << (profile ? "profile" : "C++") << " route\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

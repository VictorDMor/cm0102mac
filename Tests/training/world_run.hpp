#pragma once
#include "world_trace.hpp"

namespace cm::checks::training::world {

// Select an entire training call tree on one cloned world. Original
// selections are per family, so selecting just the root would silently
// share its C++ children between the two sides of the comparison.
struct WorldRun {
    std::unique_ptr<State> state;
    Trace trace;
    explicit WorldRun(const State& input, bool original)
        : state(clone(input)), trace(original || match_pc_profile_enabled()) {
        training_manager_diagnostics(*state).original = original;
        training_schedule_diagnostics(*state).original = original;
        training_edit_session_diagnostics(*state).original = original;
    }
    void run(Word entry, bool monitored = true) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        s.pc = entry;
        s.budget = s.executed + 50'000'000;
        s.rng_trace = monitored;
        c.set_lr(return_sentinel);
        auto* log = monitored ? &trace : nullptr;
        Scope<compat::RoutineObserver> edits(training_edit_session_diagnostics(s).observer, log);
        Scope<compat::RoutineObserver> schedules(training_schedule_diagnostics(s).observer, log);
        Scope<compat::RoutineObserver> managers(training_manager_diagnostics(s).observer, log);
        if (monitored)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == top, "training boundary " + hex_address(entry));
    }

    [[nodiscard]] Word count(Word entry) const {
        const auto calls = [](const auto& d, auto index) {
            return (d.original                   ? d.original_calls
                    : match_pc_profile_enabled() ? d.profile_original_calls
                                                 : d.returns)
                .at(index);
        };
        const auto edit = training_edit_session::Index::find(entry);
        if (edit != training_edit_session::Index::missing)
            return calls(training_edit_session_diagnostics(*state), edit);
        const auto plan = training_schedule::Index::find(entry);
        if (plan != training_schedule::Index::missing) return calls(training_schedule_diagnostics(*state), plan);
        return calls(training_manager_diagnostics(*state), training_manager::Index::find(entry));
    }
    void compare(const WorldRun& other, const std::string& label, bool monitored = true) const {
        compare_family(training_manager_diagnostics(*state), training_manager_diagnostics(*other.state),
                       label + " manager routes");
        compare_children(*state, *other.state, label);
        if (monitored) {
            require(trace.events == other.trace.events, label + " nested register trace");
            require(state->rng_ordered_digest == other.state->rng_ordered_digest, label + " RNG order");
        }
        Image(*state).compare(*other.state, label);
    }
};
} // namespace cm::checks::training::world

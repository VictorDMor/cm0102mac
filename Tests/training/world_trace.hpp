#pragma once
#include "world_input.hpp"
#include "support/family_trace.hpp"
#include "training_schedule_adapter.hpp"
#include "training_edit_session_adapter.hpp"

namespace cm::checks::training::world {
using Trace = isolated::FamilyTrace;
using isolated::compare_family;

inline void compare_children(const State& baseline, const State& active, const std::string& label) {
    compare_family(training_schedule_diagnostics(baseline), training_schedule_diagnostics(active),
                   label + " schedule routes");
    compare_family(training_edit_session_diagnostics(baseline), training_edit_session_diagnostics(active),
                   label + " edit session routes");
}

void storage(const State&, const World&);
} // namespace cm::checks::training::world

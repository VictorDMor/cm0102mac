#pragma once

#include "event_emission.hpp"
#include "event_jitter.hpp"
#include "event_participants.hpp"
#include "event_qualification.hpp"
#include "event_transition.hpp"

namespace cm::aot::match_event::native {

// The other two component roots are already owned by MATCH_ENG.
inline void run(State& state, std::uint32_t entry, SemanticDependencyDispatch* dependencies = nullptr) {
    switch (entry) {
    case 0x101ff1d0: return qualify_event(state, dependencies);
    case 0x101ff5f0: return sample_event_jitter(state, dependencies);
    case 0x101ffb70: return select_transition(state, dependencies);
    case 0x10201080: return same_actor_pair(state);
    case 0x102010c0: return compatible_actor_context(state);
    case 0x10201180: return emit_event(state, dependencies);
    case 0x10201e30: return classify_event(state);
    default: throw std::logic_error("Unknown MATCH_EVENTS owner");
    }
}
} // namespace cm::aot::match_event::native

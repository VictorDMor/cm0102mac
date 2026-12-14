#pragma once

#include "commentary_archive.hpp"
#include "commentary_live.hpp"
#include "commentary_loader.hpp"
#include "commentary_mentions.hpp"
#include "commentary_playback.hpp"
#include "commentary_player.hpp"
#include "commentary_queue.hpp"
#include "commentary_report.hpp"
#include "commentary_wait.hpp"
#include "event_emission.hpp"
#include "event_jitter.hpp"
#include "event_participants.hpp"
#include "event_qualification.hpp"
#include "event_transition.hpp"

namespace cm::aot::match_event::native {

// The other two component roots are already owned by MATCH_ENG.
inline void run(State& state, std::uint32_t entry, SemanticDependencyDispatch* dependencies = nullptr) {
    switch (entry) {
    case 0x101fef60: return construct_queue(state, dependencies);
    case 0x101ff140: return destroy_queue(state, dependencies);
    case 0x101ff180: return event_type(state);
    case 0x101ff1d0: return qualify_event(state, dependencies);
    case 0x101ff5f0: return sample_event_jitter(state, dependencies);
    case 0x101ffb70: return select_transition(state, dependencies);
    case 0x10201080: return same_actor_pair(state);
    case 0x102010c0: return compatible_actor_context(state);
    case 0x10201180: return emit_event(state, dependencies);
    case 0x10201e30: return classify_event(state);
    case 0x10201ef0: return next_commentary(state, dependencies);
    case 0x102021e0: return expand_live(state, dependencies);
    case 0x102036f0: return commentary_ready(state, dependencies);
    case 0x10203800: return expand_report(state, dependencies);
    case 0x10204710: return write_history(state, dependencies);
    case 0x10204b20: return read_history(state, dependencies);
    case 0x10204d70: return load_catalog(state, dependencies);
    case 0x10206210: return describe_player(state, dependencies);
    case 0x10206470: return first_part_width(state, dependencies);
    case 0x102064e0: return named_reference(state, dependencies);
    default: throw std::logic_error("Unknown MATCH_EVENTS owner");
    }
}
} // namespace cm::aot::match_event::native

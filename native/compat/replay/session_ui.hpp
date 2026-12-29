#pragma once

namespace cm::aot {
struct State;

// The November 24 sessions predate suspension of host additions while
// recording. These controls affect the guest's own allocation order.
// Keep this choice on the replay state, separate from host preferences.
struct ReplaySessionUI { bool legacy = false; };
ReplaySessionUI& replay_session_ui(State&);
const ReplaySessionUI& replay_session_ui(const State&);

inline bool legacy_session_ui(const State& state) { return replay_session_ui(state).legacy; }
} // namespace cm::aot

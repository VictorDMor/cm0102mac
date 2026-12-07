#pragma once

namespace cm::aot {
// The host's additions to the original's screens and menus (the Match
// Debugger's sidebar entry, Turbo match speed, New Screens and their options
// rows) change guest memory outside the original's code, and a replay has no
// host to repeat them. They stand still where a run must reproduce the original
// (launch and season captures, CM_*_ORIGINAL comparisons) and while a capture
// records; preferences are kept. Set on the game thread, read on any.
void suspend_host_additions(bool suspended);
bool host_additions_suspended();
}

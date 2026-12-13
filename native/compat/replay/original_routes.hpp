#pragma once
#include <iosfwd>

namespace cm::aot {
struct State;

// Select the per-State routes after loading or cloning a state. Only an app
// recording a private season reference forces Date and RNG to the original.
void select_original_routes(State&, bool recording, std::ostream* report = nullptr);
}

#pragma once
#include <cstdint>

namespace cm::aot {
struct State;
namespace compat {
using EntryOwner = bool (*)(State&, std::uint32_t);

// Generated in leaves.cpp. A callback-capable leaf can decline before
// this call owns a dispatch scope, even inside a nested guest call.
bool run_initial_leaf(State&);

// Enter an already selected non-leaf owner with a dispatch scope for
// observer callbacks. The caller sets the link and destination, and
// retains ordinary dispatch for probes, profiling and original resumes.
// As on the page, a declined owner must leave the entry untouched.
void run_scoped_owner(State&, std::uint32_t return_pc, EntryOwner);
} // namespace compat
} // namespace cm::aot

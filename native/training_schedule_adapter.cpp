#include "training_schedule_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/training/schedule/presets.hpp"
#include "compat/training/schedule/probe.hpp"
#include "compat/training/schedule/roster.hpp"
#include "compat/training/schedule/text.hpp"
#include "compat/training/schedule/workload.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TRAINING_SCHEDULE_ENTRY(address, function) training::schedule::function,
#include "compat/training/schedule_entries.inc"
#undef CM_TRAINING_SCHEDULE_ENTRY
});
} // namespace

bool try_modern_training_schedule(State& s, std::uint32_t entry) {
    return compat::dispatch_family<training_schedule::entries, owners, training_schedule_diagnostics>(s, entry);
}
} // namespace cm::aot

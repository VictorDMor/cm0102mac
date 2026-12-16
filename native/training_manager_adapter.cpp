#include "training_manager_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/training/adjustments.hpp"
#include "compat/training/aptitude.hpp"
#include "compat/training/archive.hpp"
#include "compat/training/club.hpp"
#include "compat/training/coaching.hpp"
#include "compat/training/daily.hpp"
#include "compat/training/defaults.hpp"
#include "compat/training/direction.hpp"
#include "compat/training/draw.hpp"
#include "compat/training/editor.hpp"
#include "compat/training/effects.hpp"
#include "compat/training/initialization.hpp"
#include "compat/training/lifecycle.hpp"
#include "compat/training/player.hpp"
#include "compat/training/positions.hpp"
#include "compat/training/progression.hpp"
#include "compat/training/retraining.hpp"
#include "compat/training/selection.hpp"
#include "compat/training/staff.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TRAINING_MANAGER_ENTRY(address, function) training::function,
#include "compat/training/entries.inc"
#undef CM_TRAINING_MANAGER_ENTRY
});
} // namespace

bool try_modern_training_manager(State& s, std::uint32_t entry) {
    return compat::dispatch_family<training_manager::entries, owners, training_manager_diagnostics>(s, entry);
}
} // namespace cm::aot

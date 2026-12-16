#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace training_manager {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TRAINING_MANAGER_ENTRY(address, function) address,
#include "compat/training/entries.inc"
#undef CM_TRAINING_MANAGER_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 32);
} // namespace training_manager

using TrainingManagerDiagnostics = compat::FamilyDiagnostics<training_manager::entries.size()>;
TrainingManagerDiagnostics& training_manager_diagnostics(State&);
const TrainingManagerDiagnostics& training_manager_diagnostics(const State&);
bool try_modern_training_manager(State&, std::uint32_t entry);

} // namespace cm::aot

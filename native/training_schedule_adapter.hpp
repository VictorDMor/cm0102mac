#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace training_schedule {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TRAINING_SCHEDULE_ENTRY(address, function) address,
#include "compat/training/schedule_entries.inc"
#undef CM_TRAINING_SCHEDULE_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace training_schedule

using TrainingScheduleDiagnostics = compat::FamilyDiagnostics<training_schedule::entries.size()>;
TrainingScheduleDiagnostics& training_schedule_diagnostics(State&);
const TrainingScheduleDiagnostics& training_schedule_diagnostics(const State&);
bool try_modern_training_schedule(State&, std::uint32_t entry);

} // namespace cm::aot

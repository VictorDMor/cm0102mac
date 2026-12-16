#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace training_edit_session {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TRAINING_EDIT_SESSION_ENTRY(address, function) address,
#include "compat/training/edit_entries.inc"
#undef CM_TRAINING_EDIT_SESSION_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 12);
} // namespace training_edit_session

using TrainingEditSessionDiagnostics = compat::FamilyDiagnostics<training_edit_session::entries.size()>;
TrainingEditSessionDiagnostics& training_edit_session_diagnostics(State&);
const TrainingEditSessionDiagnostics& training_edit_session_diagnostics(const State&);
bool try_modern_training_edit_session(State&, std::uint32_t entry);

} // namespace cm::aot

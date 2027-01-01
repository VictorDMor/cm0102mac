#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace team_award {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TEAM_AWARD_ENTRY(address, function) address,
#include "compat/team_award/entries.inc"
#undef CM_TEAM_AWARD_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace team_award

using TeamAwardDiagnostics = compat::FamilyDiagnostics<team_award::entries.size()>;
TeamAwardDiagnostics& team_award_diagnostics(State&);
const TeamAwardDiagnostics& team_award_diagnostics(const State&);
bool try_modern_team_award(State&, std::uint32_t entry);
} // namespace cm::aot

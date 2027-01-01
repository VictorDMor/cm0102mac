#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace tournament_awards {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TOURNAMENT_AWARDS_ENTRY(address, function) address,
#include "compat/tournament_awards/entries.inc"
#undef CM_TOURNAMENT_AWARDS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 9);
} // namespace tournament_awards

using TournamentAwardsDiagnostics = compat::FamilyDiagnostics<tournament_awards::entries.size()>;
TournamentAwardsDiagnostics& tournament_awards_diagnostics(State&);
const TournamentAwardsDiagnostics& tournament_awards_diagnostics(const State&);
bool try_modern_tournament_awards(State&, std::uint32_t entry);
} // namespace cm::aot

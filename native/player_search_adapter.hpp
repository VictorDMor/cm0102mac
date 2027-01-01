#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace player_search {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_PLAYER_SEARCH_ENTRY(address, function) address,
#include "compat/player_search/entries.inc"
#undef CM_PLAYER_SEARCH_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 73);
} // namespace player_search

using PlayerSearchDiagnostics = compat::FamilyDiagnostics<player_search::entries.size()>;
PlayerSearchDiagnostics& player_search_diagnostics(State&);
const PlayerSearchDiagnostics& player_search_diagnostics(const State&);
bool try_modern_player_search(State&, std::uint32_t entry);
} // namespace cm::aot

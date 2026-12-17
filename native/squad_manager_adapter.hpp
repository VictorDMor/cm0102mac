#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace squad_manager {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_SQUAD_MANAGER_ENTRY(address, function) address,
#include "compat/squad_manager/entries.inc"
#undef CM_SQUAD_MANAGER_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 16);
} // namespace squad_manager

using SquadManagerDiagnostics = compat::FamilyDiagnostics<squad_manager::entries.size()>;
SquadManagerDiagnostics& squad_manager_diagnostics(State&);
const SquadManagerDiagnostics& squad_manager_diagnostics(const State&);
bool try_modern_squad_manager(State&, std::uint32_t entry);
} // namespace cm::aot

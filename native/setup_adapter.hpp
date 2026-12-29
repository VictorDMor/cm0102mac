#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace setup {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_SETUP_ENTRY(address, function) address,
#include "compat/setup/entries.inc"
#undef CM_SETUP_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 36);
} // namespace setup

using SetupDiagnostics = compat::FamilyDiagnostics<setup::entries.size()>;
SetupDiagnostics& setup_diagnostics(State&);
const SetupDiagnostics& setup_diagnostics(const State&);
bool try_modern_setup(State&, std::uint32_t entry);
} // namespace cm::aot

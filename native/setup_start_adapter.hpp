#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace setup_start {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_SETUP_START_ENTRY(address, function) address,
#include "compat/setup_start/entries.inc"
#undef CM_SETUP_START_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 55);
} // namespace setup_start

using SetupStartDiagnostics = compat::FamilyDiagnostics<setup_start::entries.size()>;
SetupStartDiagnostics& setup_start_diagnostics(State&);
const SetupStartDiagnostics& setup_start_diagnostics(const State&);
bool try_modern_setup_start(State&, std::uint32_t entry);
} // namespace cm::aot

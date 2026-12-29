#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace area {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_AREA_ENTRY(address, function) address,
#include "compat/area/entries.inc"
#undef CM_AREA_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace area

using AreaDiagnostics = compat::FamilyDiagnostics<area::entries.size()>;
AreaDiagnostics& area_diagnostics(State&);
const AreaDiagnostics& area_diagnostics(const State&);
bool try_modern_area(State&, std::uint32_t entry);
} // namespace cm::aot

#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace stadium {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_STADIUM_ENTRY(address, function) address,
#include "compat/stadium/entries.inc"
#undef CM_STADIUM_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 16);
} // namespace stadium

using StadiumDiagnostics = compat::FamilyDiagnostics<stadium::entries.size()>;
StadiumDiagnostics& stadium_diagnostics(State&);
const StadiumDiagnostics& stadium_diagnostics(const State&);
bool try_modern_stadium(State&, std::uint32_t entry);
} // namespace cm::aot

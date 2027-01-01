#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace award_screens {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_AWARD_SCREENS_ENTRY(address, function) address,
#include "compat/award_screens/entries.inc"
#undef CM_AWARD_SCREENS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 17);
} // namespace award_screens

using AwardScreensDiagnostics = compat::FamilyDiagnostics<award_screens::entries.size()>;
AwardScreensDiagnostics& award_screens_diagnostics(State&);
const AwardScreensDiagnostics& award_screens_diagnostics(const State&);
bool try_modern_award_screens(State&, std::uint32_t entry);
} // namespace cm::aot

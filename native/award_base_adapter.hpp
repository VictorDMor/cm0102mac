#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace award_base {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_AWARD_BASE_ENTRY(address, function) address,
#include "compat/award_base/entries.inc"
#undef CM_AWARD_BASE_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 6);
} // namespace award_base

using AwardBaseDiagnostics = compat::FamilyDiagnostics<award_base::entries.size()>;
AwardBaseDiagnostics& award_base_diagnostics(State&);
const AwardBaseDiagnostics& award_base_diagnostics(const State&);
bool try_modern_award_base(State&, std::uint32_t entry);
} // namespace cm::aot

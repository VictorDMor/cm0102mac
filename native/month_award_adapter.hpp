#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace month_award {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_MONTH_AWARD_ENTRY(address, function) address,
#include "compat/month_award/entries.inc"
#undef CM_MONTH_AWARD_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 9);
} // namespace month_award

using MonthAwardDiagnostics = compat::FamilyDiagnostics<month_award::entries.size()>;
MonthAwardDiagnostics& month_award_diagnostics(State&);
const MonthAwardDiagnostics& month_award_diagnostics(const State&);
bool try_modern_month_award(State&, std::uint32_t entry);
} // namespace cm::aot

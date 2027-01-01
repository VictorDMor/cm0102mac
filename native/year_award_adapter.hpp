#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace year_award {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_YEAR_AWARD_ENTRY(address, function) address,
#include "compat/year_award/entries.inc"
#undef CM_YEAR_AWARD_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 9);
} // namespace year_award

using YearAwardDiagnostics = compat::FamilyDiagnostics<year_award::entries.size()>;
YearAwardDiagnostics& year_award_diagnostics(State&);
const YearAwardDiagnostics& year_award_diagnostics(const State&);
bool try_modern_year_award(State&, std::uint32_t entry);
} // namespace cm::aot

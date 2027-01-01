#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace month_ratings {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_MONTH_RATINGS_ENTRY(address, function) address,
#include "compat/month_ratings/entries.inc"
#undef CM_MONTH_RATINGS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 9);
} // namespace month_ratings

using MonthRatingsDiagnostics = compat::FamilyDiagnostics<month_ratings::entries.size()>;
MonthRatingsDiagnostics& month_ratings_diagnostics(State&);
const MonthRatingsDiagnostics& month_ratings_diagnostics(const State&);
bool try_modern_month_ratings(State&, std::uint32_t entry);
} // namespace cm::aot

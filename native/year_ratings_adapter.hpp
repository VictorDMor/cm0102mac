#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace year_ratings {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_YEAR_RATINGS_ENTRY(address, function) address,
#include "compat/year_ratings/entries.inc"
#undef CM_YEAR_RATINGS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 16);
} // namespace year_ratings

using YearRatingsDiagnostics = compat::FamilyDiagnostics<year_ratings::entries.size()>;
YearRatingsDiagnostics& year_ratings_diagnostics(State&);
const YearRatingsDiagnostics& year_ratings_diagnostics(const State&);
bool try_modern_year_ratings(State&, std::uint32_t entry);
} // namespace cm::aot

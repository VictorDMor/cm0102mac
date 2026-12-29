#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace match_day {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_MATCH_DAY_ENTRY(address, function) address,
#include "compat/match_day/entries.inc"
#undef CM_MATCH_DAY_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 19);
} // namespace match_day

using MatchDayDiagnostics = compat::FamilyDiagnostics<match_day::entries.size()>;
MatchDayDiagnostics& match_day_diagnostics(State&);
const MatchDayDiagnostics& match_day_diagnostics(const State&);
bool try_modern_match_day(State&, std::uint32_t entry);
} // namespace cm::aot

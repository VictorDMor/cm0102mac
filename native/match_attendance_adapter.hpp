#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace match_attendance {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_MATCH_ATTENDANCE_ENTRY(address, function) address,
#include "compat/match_attendance/entries.inc"
#undef CM_MATCH_ATTENDANCE_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 3);
} // namespace match_attendance

using MatchAttendanceDiagnostics = compat::FamilyDiagnostics<match_attendance::entries.size()>;
MatchAttendanceDiagnostics& match_attendance_diagnostics(State&);
const MatchAttendanceDiagnostics& match_attendance_diagnostics(const State&);
bool try_modern_match_attendance(State&, std::uint32_t entry);
} // namespace cm::aot

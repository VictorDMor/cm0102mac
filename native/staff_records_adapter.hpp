#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace staff_records {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_STAFF_RECORDS_ENTRY(address, function) address,
#include "compat/staff_records/entries.inc"
#undef CM_STAFF_RECORDS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 41);
} // namespace staff_records

using StaffRecordsDiagnostics = compat::FamilyDiagnostics<staff_records::entries.size()>;
StaffRecordsDiagnostics& staff_records_diagnostics(State&);
const StaffRecordsDiagnostics& staff_records_diagnostics(const State&);
bool try_modern_staff_records(State&, std::uint32_t entry);
} // namespace cm::aot

#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace virtual_staff {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_VIRTUAL_STAFF_ENTRY(address, function) address,
#include "compat/virtual_staff/entries.inc"
#undef CM_VIRTUAL_STAFF_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace virtual_staff

using VirtualStaffDiagnostics = compat::FamilyDiagnostics<virtual_staff::entries.size()>;
VirtualStaffDiagnostics& virtual_staff_diagnostics(State&);
const VirtualStaffDiagnostics& virtual_staff_diagnostics(const State&);
bool try_modern_virtual_staff(State&, std::uint32_t entry);
} // namespace cm::aot

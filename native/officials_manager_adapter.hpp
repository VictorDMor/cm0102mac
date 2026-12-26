#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace officials_manager {
namespace entry {
#define CM_OFFICIALS_MANAGER_ENTRY(address, function) inline constexpr std::uint32_t function = address;
#include "compat/officials_manager/entries.inc"
#undef CM_OFFICIALS_MANAGER_ENTRY
} // namespace entry
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_OFFICIALS_MANAGER_ENTRY(address, function) address,
#include "compat/officials_manager/entries.inc"
#undef CM_OFFICIALS_MANAGER_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 22);
} // namespace officials_manager

using OfficialsManagerDiagnostics = compat::FamilyDiagnostics<officials_manager::entries.size()>;
OfficialsManagerDiagnostics& officials_manager_diagnostics(State&);
const OfficialsManagerDiagnostics& officials_manager_diagnostics(const State&);
bool try_modern_officials_manager(State&, std::uint32_t entry);
} // namespace cm::aot

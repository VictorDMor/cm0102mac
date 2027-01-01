#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace menubar {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_MENUBAR_ENTRY(address, function) address,
#include "compat/menubar/entries.inc"
#undef CM_MENUBAR_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace menubar

using MenubarDiagnostics = compat::FamilyDiagnostics<menubar::entries.size()>;
MenubarDiagnostics& menubar_diagnostics(State&);
const MenubarDiagnostics& menubar_diagnostics(const State&);
bool try_modern_menubar(State&, std::uint32_t entry);
} // namespace cm::aot

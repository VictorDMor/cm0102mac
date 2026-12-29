#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace gui_utils {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_GUI_UTILS_ENTRY(address, function) address,
#include "compat/gui_utils/entries.inc"
#undef CM_GUI_UTILS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 6);
} // namespace gui_utils

using GuiUtilsDiagnostics = compat::FamilyDiagnostics<gui_utils::entries.size()>;
GuiUtilsDiagnostics& gui_utils_diagnostics(State&);
const GuiUtilsDiagnostics& gui_utils_diagnostics(const State&);
bool try_modern_gui_utils(State&, std::uint32_t entry);
} // namespace cm::aot

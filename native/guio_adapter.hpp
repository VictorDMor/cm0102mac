#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace guio {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_GUIO_ENTRY(address, function) address,
#include "compat/guio/entries.inc"
#undef CM_GUIO_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 8);
} // namespace guio

using GuioDiagnostics = compat::FamilyDiagnostics<guio::entries.size()>;
GuioDiagnostics& guio_diagnostics(State&);
const GuioDiagnostics& guio_diagnostics(const State&);
bool try_modern_guio(State&, std::uint32_t entry);
} // namespace cm::aot

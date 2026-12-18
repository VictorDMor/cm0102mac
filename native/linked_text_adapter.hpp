#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace linked_text {
namespace entry {
#define CM_LINKED_TEXT_ENTRY(address, function) inline constexpr std::uint32_t function = address;
#include "compat/linked_text/entries.inc"
#undef CM_LINKED_TEXT_ENTRY
} // namespace entry
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_LINKED_TEXT_ENTRY(address, function) address,
#include "compat/linked_text/entries.inc"
#undef CM_LINKED_TEXT_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 8);
} // namespace linked_text

using LinkedTextDiagnostics = compat::FamilyDiagnostics<linked_text::entries.size()>;
LinkedTextDiagnostics& linked_text_diagnostics(State&);
const LinkedTextDiagnostics& linked_text_diagnostics(const State&);
bool try_modern_linked_text(State&, std::uint32_t entry);
} // namespace cm::aot

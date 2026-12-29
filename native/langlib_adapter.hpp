#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace langlib {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_LANGLIB_ENTRY(address, function) address,
#include "compat/langlib/entries.inc"
#undef CM_LANGLIB_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 7);
} // namespace langlib

using LanglibDiagnostics = compat::FamilyDiagnostics<langlib::entries.size()>;
LanglibDiagnostics& langlib_diagnostics(State&);
const LanglibDiagnostics& langlib_diagnostics(const State&);
bool try_modern_langlib(State&, std::uint32_t entry);
} // namespace cm::aot

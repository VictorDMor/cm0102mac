#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace domestic_awards {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_DOMESTIC_AWARDS_ENTRY(address, function) address,
#include "compat/domestic_awards/entries.inc"
#undef CM_DOMESTIC_AWARDS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 150);
} // namespace domestic_awards

using DomesticAwardsDiagnostics = compat::FamilyDiagnostics<domestic_awards::entries.size()>;
DomesticAwardsDiagnostics& domestic_awards_diagnostics(State&);
const DomesticAwardsDiagnostics& domestic_awards_diagnostics(const State&);
bool try_modern_domestic_awards(State&, std::uint32_t entry);
} // namespace cm::aot

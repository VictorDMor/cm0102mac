#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace ruling_body {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_RULING_BODY_ENTRY(address, function) address,
#include "compat/ruling_body/entries.inc"
#undef CM_RULING_BODY_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 23);
} // namespace ruling_body

using RulingBodyDiagnostics = compat::FamilyDiagnostics<ruling_body::entries.size()>;
RulingBodyDiagnostics& ruling_body_diagnostics(State&);
const RulingBodyDiagnostics& ruling_body_diagnostics(const State&);
bool try_modern_ruling_body(State&, std::uint32_t entry);
} // namespace cm::aot

#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace zipdir {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_ZIPDIR_ENTRY(address, function) address,
#include "compat/zipdir/entries.inc"
#undef CM_ZIPDIR_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 14);
} // namespace zipdir

using ZipdirDiagnostics = compat::FamilyDiagnostics<zipdir::entries.size()>;
ZipdirDiagnostics& zipdir_diagnostics(State&);
const ZipdirDiagnostics& zipdir_diagnostics(const State&);
bool try_modern_zipdir(State&, std::uint32_t entry);
} // namespace cm::aot

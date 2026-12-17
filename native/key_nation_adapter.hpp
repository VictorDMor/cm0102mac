#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace key_nation {
// This one source entry remains in the engine startup dispatcher.
inline constexpr std::uint32_t startup = 0x101935b0;
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_KEY_NATION_ENTRY(address, function) address,
#include "compat/key_nation/entries.inc"
#undef CM_KEY_NATION_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 26);
} // namespace key_nation

using KeyNationDiagnostics = compat::FamilyDiagnostics<key_nation::entries.size()>;
KeyNationDiagnostics& key_nation_diagnostics(State&);
const KeyNationDiagnostics& key_nation_diagnostics(const State&);
bool try_modern_key_nation(State&, std::uint32_t entry);
} // namespace cm::aot

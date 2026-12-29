#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace file_llist {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_FILE_LLIST_ENTRY(address, function) address,
#include "compat/file_llist/entries.inc"
#undef CM_FILE_LLIST_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 6);
} // namespace file_llist

using FileLListDiagnostics = compat::FamilyDiagnostics<file_llist::entries.size()>;
FileLListDiagnostics& file_llist_diagnostics(State&);
const FileLListDiagnostics& file_llist_diagnostics(const State&);
bool try_modern_file_llist(State&, std::uint32_t entry);
} // namespace cm::aot

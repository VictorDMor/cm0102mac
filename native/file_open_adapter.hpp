#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace file_open {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_FILE_OPEN_ENTRY(address, function) address,
#include "compat/file_open/entries.inc"
#undef CM_FILE_OPEN_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 2);
} // namespace file_open

using FileOpenDiagnostics = compat::FamilyDiagnostics<file_open::entries.size()>;
FileOpenDiagnostics& file_open_diagnostics(State&);
const FileOpenDiagnostics& file_open_diagnostics(const State&);
bool try_modern_file_open(State&, std::uint32_t entry);
} // namespace cm::aot

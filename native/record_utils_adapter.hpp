#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace record_utils {
namespace entry {
#define CM_RECORD_UTILS_ENTRY(address, function) inline constexpr std::uint32_t function = address;
#include "compat/record_utils/entries.inc"
#undef CM_RECORD_UTILS_ENTRY
} // namespace entry
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_RECORD_UTILS_ENTRY(address, function) address,
#include "compat/record_utils/entries.inc"
#undef CM_RECORD_UTILS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 14);
} // namespace record_utils

using RecordUtilsDiagnostics = compat::FamilyDiagnostics<record_utils::entries.size()>;
RecordUtilsDiagnostics& record_utils_diagnostics(State&);
const RecordUtilsDiagnostics& record_utils_diagnostics(const State&);
bool try_modern_record_utils(State&, std::uint32_t entry);
} // namespace cm::aot

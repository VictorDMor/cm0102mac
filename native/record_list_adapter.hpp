#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace record_list {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_RECORD_LIST_ENTRY(address, function) address,
#include "compat/record_list/entries.inc"
#undef CM_RECORD_LIST_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 7);
} // namespace record_list

using RecordListDiagnostics = compat::FamilyDiagnostics<record_list::entries.size()>;
RecordListDiagnostics& record_list_diagnostics(State&);
const RecordListDiagnostics& record_list_diagnostics(const State&);
bool try_modern_record_list(State&, std::uint32_t entry);
} // namespace cm::aot

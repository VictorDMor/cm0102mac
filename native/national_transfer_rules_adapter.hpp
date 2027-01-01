#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace national_transfer_rules {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_NATIONAL_TRANSFER_RULES_ENTRY(address, function) address,
#include "compat/national_transfer_rules/entries.inc"
#undef CM_NATIONAL_TRANSFER_RULES_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 172);
} // namespace national_transfer_rules

using NationalTransferRulesDiagnostics = compat::FamilyDiagnostics<national_transfer_rules::entries.size()>;
NationalTransferRulesDiagnostics& national_transfer_rules_diagnostics(State&);
const NationalTransferRulesDiagnostics& national_transfer_rules_diagnostics(const State&);
bool try_modern_national_transfer_rules(State&, std::uint32_t entry);
} // namespace cm::aot

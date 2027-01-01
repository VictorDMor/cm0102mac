#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace transfer_rule_base {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TRANSFER_RULE_BASE_ENTRY(address, function) address,
#include "compat/transfer_rule_base/entries.inc"
#undef CM_TRANSFER_RULE_BASE_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 11);
} // namespace transfer_rule_base

using TransferRuleBaseDiagnostics = compat::FamilyDiagnostics<transfer_rule_base::entries.size()>;
TransferRuleBaseDiagnostics& transfer_rule_base_diagnostics(State&);
const TransferRuleBaseDiagnostics& transfer_rule_base_diagnostics(const State&);
bool try_modern_transfer_rule_base(State&, std::uint32_t entry);
} // namespace cm::aot

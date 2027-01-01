#include "transfer_rule_base_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/transfer_rule_base/calendar.hpp"
#include "compat/transfer_rule_base/registration.hpp"
#include "compat/transfer_rule_base/availability.hpp"
#include "compat/transfer_rule_base/news.hpp"

namespace cm::aot {
namespace transfer_rule_base {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TRANSFER_RULE_BASE_ENTRY(address, function) function,
#include "compat/transfer_rule_base/entries.inc"
#undef CM_TRANSFER_RULE_BASE_ENTRY
});
} // namespace transfer_rule_base
bool try_modern_transfer_rule_base(State& s, std::uint32_t entry) {
    return compat::dispatch_family<transfer_rule_base::entries, transfer_rule_base::owners, transfer_rule_base_diagnostics>(s, entry);
}
} // namespace cm::aot

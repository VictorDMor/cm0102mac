#include "national_transfer_rules_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/national_transfer_rules/calendar.hpp"
#include "compat/national_transfer_rules/quotas.hpp"
#include "compat/national_transfer_rules/contracts.hpp"
#include "compat/national_transfer_rules/counters.hpp"
#include "compat/national_transfer_rules/availability.hpp"
#include "compat/national_transfer_rules/registration.hpp"
#include "compat/national_transfer_rules/exchanges.hpp"
#include "compat/national_transfer_rules/news.hpp"
#include "compat/national_transfer_rules/description.hpp"
#include "compat/national_transfer_rules/domestic.hpp"
#include "compat/national_transfer_rules/loan_limits.hpp"

namespace cm::aot {
namespace national_transfer_rules {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_NATIONAL_TRANSFER_RULES_ENTRY(address, function) function,
#include "compat/national_transfer_rules/entries.inc"
#undef CM_NATIONAL_TRANSFER_RULES_ENTRY
});
} // namespace national_transfer_rules
bool try_modern_national_transfer_rules(State& s, std::uint32_t entry) {
    return compat::dispatch_family<national_transfer_rules::entries, national_transfer_rules::owners, national_transfer_rules_diagnostics>(s, entry);
}
} // namespace cm::aot

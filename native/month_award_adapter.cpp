#include "month_award_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/month_award/archive.hpp"
#include "compat/month_award/publication.hpp"
#include "compat/month_award/description.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_MONTH_AWARD_ENTRY(address, function) month_award::function,
#include "compat/month_award/entries.inc"
#undef CM_MONTH_AWARD_ENTRY
});
} // namespace
bool try_modern_month_award(State& s, std::uint32_t entry) {
    return compat::dispatch_family<month_award::entries, owners, month_award_diagnostics>(s, entry);
}
} // namespace cm::aot

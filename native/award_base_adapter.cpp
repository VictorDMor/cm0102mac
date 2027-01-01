#include "award_base_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/award_base/lifecycle.hpp"
#include "compat/award_base/reputation.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_AWARD_BASE_ENTRY(address, function) award_base::function,
#include "compat/award_base/entries.inc"
#undef CM_AWARD_BASE_ENTRY
});
} // namespace
bool try_modern_award_base(State& s, std::uint32_t entry) {
    return compat::dispatch_family<award_base::entries, owners, award_base_diagnostics>(s, entry);
}
} // namespace cm::aot

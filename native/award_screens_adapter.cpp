#include "award_screens_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/award_screens/history.hpp"
#include "compat/award_screens/actions.hpp"
#include "compat/award_screens/team.hpp"

namespace cm::aot {
namespace award_screens {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_AWARD_SCREENS_ENTRY(address, function) function,
#include "compat/award_screens/entries.inc"
#undef CM_AWARD_SCREENS_ENTRY
});
} // namespace award_screens
bool try_modern_award_screens(State& s, std::uint32_t entry) {
    return compat::dispatch_family<award_screens::entries, award_screens::owners, award_screens_diagnostics>(s, entry);
}
} // namespace cm::aot

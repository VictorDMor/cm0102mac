#include "team_award_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/team_award/selection.hpp"
#include "compat/team_award/archive.hpp"
#include "compat/team_award/publication.hpp"
#include "compat/team_award/description.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TEAM_AWARD_ENTRY(address, function) team_award::function,
#include "compat/team_award/entries.inc"
#undef CM_TEAM_AWARD_ENTRY
});
} // namespace
bool try_modern_team_award(State& s, std::uint32_t entry) {
    return compat::dispatch_family<team_award::entries, owners, team_award_diagnostics>(s, entry);
}
} // namespace cm::aot

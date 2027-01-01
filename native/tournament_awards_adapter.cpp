#include "tournament_awards_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/tournament_awards/registration.hpp"
#include "compat/tournament_awards/publication.hpp"

namespace cm::aot {
namespace tournament_awards {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TOURNAMENT_AWARDS_ENTRY(address, function) function,
#include "compat/tournament_awards/entries.inc"
#undef CM_TOURNAMENT_AWARDS_ENTRY
});
} // namespace tournament_awards
bool try_modern_tournament_awards(State& s, std::uint32_t entry) {
    return compat::dispatch_family<tournament_awards::entries, tournament_awards::owners, tournament_awards_diagnostics>(s, entry);
}
} // namespace cm::aot

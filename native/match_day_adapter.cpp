#include "match_day_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/match_day/build.hpp"
#include "compat/match_day/queue.hpp"
#include "compat/match_day/simulation.hpp"
#include "compat/match_day/detail.hpp"
#include "compat/match_day/result.hpp"
#include "compat/match_day/ratings.hpp"
#include "compat/match_day/events.hpp"
#include "compat/match_day/reactions.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_MATCH_DAY_ENTRY(address, function) match_day::function,
#include "compat/match_day/entries.inc"
#undef CM_MATCH_DAY_ENTRY
});
} // namespace
bool try_modern_match_day(State& s, std::uint32_t entry) {
    return compat::dispatch_family<match_day::entries, owners, match_day_diagnostics>(s, entry);
}
} // namespace cm::aot

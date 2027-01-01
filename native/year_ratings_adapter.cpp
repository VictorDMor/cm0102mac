#include "year_ratings_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/year_ratings/archive.hpp"
#include "compat/year_ratings/ratings.hpp"
#include "compat/year_ratings/attack.hpp"
#include "compat/year_ratings/selection.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_YEAR_RATINGS_ENTRY(address, function) year_ratings::function,
#include "compat/year_ratings/entries.inc"
#undef CM_YEAR_RATINGS_ENTRY
});
} // namespace
bool try_modern_year_ratings(State& s, std::uint32_t entry) {
    return compat::dispatch_family<year_ratings::entries, owners, year_ratings_diagnostics>(s, entry);
}
} // namespace cm::aot

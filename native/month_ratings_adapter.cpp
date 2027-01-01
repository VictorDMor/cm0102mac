#include "month_ratings_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/month_ratings/archive.hpp"
#include "compat/month_ratings/ratings.hpp"
#include "compat/month_ratings/selection.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_MONTH_RATINGS_ENTRY(address, function) month_ratings::function,
#include "compat/month_ratings/entries.inc"
#undef CM_MONTH_RATINGS_ENTRY
});
} // namespace
bool try_modern_month_ratings(State& s, std::uint32_t entry) {
    return compat::dispatch_family<month_ratings::entries, owners, month_ratings_diagnostics>(s, entry);
}
} // namespace cm::aot

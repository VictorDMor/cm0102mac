#include "domestic_awards_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/domestic_awards/constructor.hpp"
#include "compat/domestic_awards/register.hpp"
#include "compat/domestic_awards/recent.hpp"
#include "compat/domestic_awards/month.hpp"
#include "compat/domestic_awards/publish.hpp"
#include "compat/domestic_awards/ranked_publication.hpp"
#include "compat/domestic_awards/national.hpp"
#include "compat/domestic_awards/variants.hpp"

namespace cm::aot {
namespace domestic_awards {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_DOMESTIC_AWARDS_ENTRY(address, function) function,
#include "compat/domestic_awards/entries.inc"
#undef CM_DOMESTIC_AWARDS_ENTRY
});
} // namespace domestic_awards
bool try_modern_domestic_awards(State& s, std::uint32_t entry) {
    return compat::dispatch_family<domestic_awards::entries, domestic_awards::owners, domestic_awards_diagnostics>(s, entry);
}
} // namespace cm::aot

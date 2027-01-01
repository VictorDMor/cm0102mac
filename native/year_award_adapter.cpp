#include "year_award_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/year_award/archive.hpp"
#include "compat/year_award/publication.hpp"
#include "compat/year_award/description.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_YEAR_AWARD_ENTRY(address, function) year_award::function,
#include "compat/year_award/entries.inc"
#undef CM_YEAR_AWARD_ENTRY
});
} // namespace
bool try_modern_year_award(State& s, std::uint32_t entry) {
    return compat::dispatch_family<year_award::entries, owners, year_award_diagnostics>(s, entry);
}
} // namespace cm::aot

#include "fixture_filter_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/fixture_filter/filters.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_FIXTURE_FILTER_ENTRY(address, function) fixture_filter::function,
#include "compat/fixture_filter/entries.inc"
#undef CM_FIXTURE_FILTER_ENTRY
});
} // namespace
bool try_modern_fixture_filter(State& s, std::uint32_t entry) {
    return compat::dispatch_family<fixture_filter::entries, owners, fixture_filter_diagnostics>(s, entry);
}
} // namespace cm::aot

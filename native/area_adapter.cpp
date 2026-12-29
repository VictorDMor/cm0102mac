#include "area_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/area/records.hpp"
#include "compat/area/drawing.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_AREA_ENTRY(address, function) area::function,
#include "compat/area/entries.inc"
#undef CM_AREA_ENTRY
});
} // namespace
bool try_modern_area(State& s, std::uint32_t entry) {
    return compat::dispatch_family<area::entries, owners, area_diagnostics>(s, entry);
}
} // namespace cm::aot

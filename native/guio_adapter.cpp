#include "guio_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/guio/records.hpp"
#include "compat/guio/drawing.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_GUIO_ENTRY(address, function) guio::function,
#include "compat/guio/entries.inc"
#undef CM_GUIO_ENTRY
});
} // namespace
bool try_modern_guio(State& s, std::uint32_t entry) {
    return compat::dispatch_family<guio::entries, owners, guio_diagnostics>(s, entry);
}
} // namespace cm::aot

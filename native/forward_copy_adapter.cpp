#include "forward_copy_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/runtime/forward_copy.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_FORWARD_COPY_ENTRY(address, function) compat::function,
#include "compat/runtime/forward_copy_entries.inc"
#undef CM_FORWARD_COPY_ENTRY
});
} // namespace

bool try_modern_forward_copy(State& s, std::uint32_t entry) {
    return compat::dispatch_family<forward_copy::entries, owners, forward_copy_diagnostics>(s, entry);
}
} // namespace cm::aot

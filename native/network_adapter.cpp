#include "network_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/network/receive.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_NETWORK_ENTRY(address, function) network::function,
#include "compat/network/entries.inc"
#undef CM_NETWORK_ENTRY
});
} // namespace
bool try_modern_network(State& s, std::uint32_t entry) {
    return compat::dispatch_family<network::entries, owners, network_diagnostics>(s, entry);
}
} // namespace cm::aot

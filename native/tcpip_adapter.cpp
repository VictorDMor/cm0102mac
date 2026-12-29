#include "tcpip_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/tcpip/endpoints.hpp"
#include "compat/tcpip/streams.hpp"
#include "compat/tcpip/datagrams.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_TCPIP_ENTRY(address, function) tcpip::function,
#include "compat/tcpip/entries.inc"
#undef CM_TCPIP_ENTRY
});
} // namespace
bool try_modern_tcpip(State& s, std::uint32_t entry) {
    return compat::dispatch_family<tcpip::entries, owners, tcpip_diagnostics>(s, entry);
}
} // namespace cm::aot

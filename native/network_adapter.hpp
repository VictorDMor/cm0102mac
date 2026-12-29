#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace network {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_NETWORK_ENTRY(address, function) address,
#include "compat/network/entries.inc"
#undef CM_NETWORK_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 8);
} // namespace network

using NetworkDiagnostics = compat::FamilyDiagnostics<network::entries.size()>;
NetworkDiagnostics& network_diagnostics(State&);
const NetworkDiagnostics& network_diagnostics(const State&);
bool try_modern_network(State&, std::uint32_t entry);
} // namespace cm::aot

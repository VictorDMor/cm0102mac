#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace tcpip {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_TCPIP_ENTRY(address, function) address,
#include "compat/tcpip/entries.inc"
#undef CM_TCPIP_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 23);
} // namespace tcpip

using TcpipDiagnostics = compat::FamilyDiagnostics<tcpip::entries.size()>;
TcpipDiagnostics& tcpip_diagnostics(State&);
const TcpipDiagnostics& tcpip_diagnostics(const State&);
bool try_modern_tcpip(State&, std::uint32_t entry);
} // namespace cm::aot

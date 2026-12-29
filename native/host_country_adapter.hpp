#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace host_country {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_HOST_COUNTRY_ENTRY(address, function) address,
#include "compat/host_country/entries.inc"
#undef CM_HOST_COUNTRY_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 15);
} // namespace host_country

using HostCountryDiagnostics = compat::FamilyDiagnostics<host_country::entries.size()>;
HostCountryDiagnostics& host_country_diagnostics(State&);
const HostCountryDiagnostics& host_country_diagnostics(const State&);
bool try_modern_host_country(State&, std::uint32_t entry);
} // namespace cm::aot

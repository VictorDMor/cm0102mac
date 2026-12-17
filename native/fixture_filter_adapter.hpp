#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace fixture_filter {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_FIXTURE_FILTER_ENTRY(address, function) address,
#include "compat/fixture_filter/entries.inc"
#undef CM_FIXTURE_FILTER_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 3);
} // namespace fixture_filter

using FixtureFilterDiagnostics = compat::FamilyDiagnostics<fixture_filter::entries.size()>;
FixtureFilterDiagnostics& fixture_filter_diagnostics(State&);
const FixtureFilterDiagnostics& fixture_filter_diagnostics(const State&);
bool try_modern_fixture_filter(State&, std::uint32_t entry);
} // namespace cm::aot

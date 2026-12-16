#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace forward_copy {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_FORWARD_COPY_ENTRY(address, function) address,
#include "compat/runtime/forward_copy_entries.inc"
#undef CM_FORWARD_COPY_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 1);
} // namespace forward_copy

using ForwardCopyDiagnostics = compat::FamilyDiagnostics<forward_copy::entries.size()>;
ForwardCopyDiagnostics& forward_copy_diagnostics(State&);
const ForwardCopyDiagnostics& forward_copy_diagnostics(const State&);
bool try_modern_forward_copy(State&, std::uint32_t entry);

} // namespace cm::aot

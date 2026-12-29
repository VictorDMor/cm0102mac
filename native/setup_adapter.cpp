#include "setup_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/setup/competitions.hpp"

namespace cm::aot {
namespace {
using setup::Row;
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_SETUP_ENTRY(address, function) setup::function,
#include "compat/setup/entries.inc"
#undef CM_SETUP_ENTRY
});
} // namespace
bool try_modern_setup(State& s, std::uint32_t entry) {
    return compat::dispatch_family<setup::entries, owners, setup_diagnostics>(s, entry);
}
} // namespace cm::aot

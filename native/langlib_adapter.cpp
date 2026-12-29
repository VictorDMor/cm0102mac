#include "langlib_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/langlib/records.hpp"
#include "compat/langlib/substitute.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_LANGLIB_ENTRY(address, function) langlib::function,
#include "compat/langlib/entries.inc"
#undef CM_LANGLIB_ENTRY
});
} // namespace
bool try_modern_langlib(State& s, std::uint32_t entry) {
    return compat::dispatch_family<langlib::entries, owners, langlib_diagnostics>(s, entry);
}
} // namespace cm::aot

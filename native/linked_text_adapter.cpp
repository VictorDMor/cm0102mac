#include "linked_text_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/linked_text/lifetime.hpp"
#include "compat/linked_text/content.hpp"
#include "compat/linked_text/render.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_LINKED_TEXT_ENTRY(address, function) linked_text::function,
#include "compat/linked_text/entries.inc"
#undef CM_LINKED_TEXT_ENTRY
});
} // namespace
bool try_modern_linked_text(State& s, std::uint32_t entry) {
    return compat::dispatch_family<linked_text::entries, owners, linked_text_diagnostics>(s, entry);
}
} // namespace cm::aot

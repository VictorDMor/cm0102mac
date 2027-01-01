#include "menubar_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/menubar/chat_action.hpp"
#include "compat/menubar/competitions.hpp"
#include "compat/menubar/managers.hpp"
#include "compat/menubar/shortcut.hpp"
#include "compat/menubar/action.hpp"
#include "compat/menubar/sidebar.hpp"

namespace cm::aot {
namespace menubar {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_MENUBAR_ENTRY(address, function) function,
#include "compat/menubar/entries.inc"
#undef CM_MENUBAR_ENTRY
});
} // namespace menubar
bool try_modern_menubar(State& s, std::uint32_t entry) {
    return compat::dispatch_family<menubar::entries, menubar::owners, menubar_diagnostics>(s, entry);
}
} // namespace cm::aot

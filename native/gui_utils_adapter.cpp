#include "gui_utils_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/gui_utils/panels.hpp"
#include "compat/gui_utils/controls.hpp"
#include "compat/gui_utils/choices.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_GUI_UTILS_ENTRY(address, function) gui_utils::function,
#include "compat/gui_utils/entries.inc"
#undef CM_GUI_UTILS_ENTRY
});
} // namespace
bool try_modern_gui_utils(State& s, std::uint32_t entry) {
    return compat::dispatch_family<gui_utils::entries, owners, gui_utils_diagnostics>(s, entry);
}
} // namespace cm::aot

#include "squad_manager_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/squad_manager/enrollment.hpp"
#include "compat/squad_manager/individual.hpp"
#include "compat/squad_manager/notice.hpp"
#include "compat/squad_manager/numbers.hpp"
#include "compat/squad_manager/registration.hpp"
#include "compat/squad_manager/squad_text.hpp"
#include "compat/squad_manager/storage.hpp"
#include "compat/squad_manager/team.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_SQUAD_MANAGER_ENTRY(address, function) squad_manager::function,
#include "compat/squad_manager/entries.inc"
#undef CM_SQUAD_MANAGER_ENTRY
});
} // namespace
bool try_modern_squad_manager(State& s, std::uint32_t entry) {
    return compat::dispatch_family<squad_manager::entries, owners, squad_manager_diagnostics>(s, entry);
}
} // namespace cm::aot

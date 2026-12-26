#include "officials_manager_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/officials_manager/appointments.hpp"
#include "compat/officials_manager/construct.hpp"
#include "compat/officials_manager/duties.hpp"
#include "compat/officials_manager/expand.hpp"
#include "compat/officials_manager/grades.hpp"
#include "compat/officials_manager/groups.hpp"
#include "compat/officials_manager/lifetime.hpp"
#include "compat/officials_manager/pools.hpp"
#include "compat/officials_manager/profile.hpp"
#include "compat/officials_manager/reader.hpp"
#include "compat/officials_manager/season.hpp"
#include "compat/officials_manager/sort.hpp"
#include "compat/officials_manager/writer.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_OFFICIALS_MANAGER_ENTRY(address, function) officials_manager::function,
#include "compat/officials_manager/entries.inc"
#undef CM_OFFICIALS_MANAGER_ENTRY
});
} // namespace
bool try_modern_officials_manager(State& s, std::uint32_t entry) {
    const unsigned results = RoutineChecker::result_r3 |
        (entry == officials_manager::entry::average_grade ? RoutineChecker::result_f1 : 0);
    return compat::dispatch_family<officials_manager::entries, owners, officials_manager_diagnostics>(
        s, entry, results);
}
} // namespace cm::aot
